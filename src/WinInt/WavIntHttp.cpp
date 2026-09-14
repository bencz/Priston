#include "WavIntHttp.h"

#include "RingBuff.h"
#include "WinIntThread.h"
#include "ZipLib.h"

#include <curl/curl.h>

#include <array>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

namespace
{
constexpr int MaximumConnectAttempts = 2;
constexpr std::size_t MaximumDownloadSize = MAX_ZIP_BUFF_SIZE;
constexpr std::size_t MaximumQueuedUrls = 10;

CRingBuff<SWavDownUrl, static_cast<int>(MaximumQueuedUrls)> downloadQueue;
std::array<SWavDownUrl, MaximumQueuedUrls> pendingDownloads{};
std::mutex downloadMutex;
std::string baseUrl;
bool initialized = false;

size_t AppendDownload(void* contents, size_t itemSize, size_t itemCount, void* userData)
{
    if(!userData || itemSize == 0)
        return 0;
    if(itemCount > MaximumDownloadSize / itemSize)
        return 0;

    const std::size_t byteCount = itemSize * itemCount;
    auto& destination = *static_cast<std::vector<BYTE>*>(userData);
    if(byteCount > MaximumDownloadSize - destination.size())
        return 0;

    const BYTE* first = static_cast<const BYTE*>(contents);
    destination.insert(destination.end(), first, first + byteCount);
    return byteCount;
}

bool Download(const std::string& url, std::vector<BYTE>& data)
{
    for(int attempt = 0; attempt < MaximumConnectAttempts; ++attempt)
    {
        data.clear();
        CURL* request = curl_easy_init();
        if(!request)
            return false;

        curl_easy_setopt(request, CURLOPT_URL, url.c_str());
        curl_easy_setopt(request, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(request, CURLOPT_MAXREDIRS, 5L);
        curl_easy_setopt(request, CURLOPT_CONNECTTIMEOUT_MS, 5000L);
        curl_easy_setopt(request, CURLOPT_TIMEOUT_MS, 15000L);
        curl_easy_setopt(request, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(request, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(request, CURLOPT_USERAGENT, "PristonTale/15.12.2");
        curl_easy_setopt(request, CURLOPT_WRITEFUNCTION, &AppendDownload);
        curl_easy_setopt(request, CURLOPT_WRITEDATA, &data);

        const CURLcode result = curl_easy_perform(request);
        long status = 0;
        curl_easy_getinfo(request, CURLINFO_RESPONSE_CODE, &status);
        curl_easy_cleanup(request);
        if(result == CURLE_OK && status >= 200 && status < 300)
            return true;
    }
    data.clear();
    return false;
}

bool DownloadAndExtract(const SWavDownUrl& request)
{
    if(!initialized || request.szRemainderUrl[0] == 0)
        return false;

    const std::string remainder(request.szRemainderUrl);
    if(remainder.find("://") != std::string::npos ||
       remainder.find("..") != std::string::npos ||
       remainder.front() == '/' || remainder.front() == '\\')
        return false;

    std::vector<BYTE> data;
    if(!Download(baseUrl + remainder, data) || data.size() < sizeof(SZIP_HEADER))
        return false;

    SZIP_HEADER header{};
    std::memcpy(&header, data.data(), sizeof(header));
    if(header.Type != ZIP_FORMAT_VERSION ||
       header.TotalFileSize != data.size() ||
       header.TotalFileSize != sizeof(SZIP_HEADER) + header.ZipSize ||
       header.TotalOrgSize == 0 ||
       header.TotalOrgSize > MAX_ZIP_BUFF_SIZE)
        return false;

    return UnZipDataToDirectory(
        const_cast<char*>("SaveData/TalkWav/"), data.data()) == ZIP_OK;
}
}

int CreateWavIntHttp(char* wavUrlBasis)
{
    if(!wavUrlBasis || !wavUrlBasis[0])
        return FALSE;

    std::lock_guard<std::mutex> lock(downloadMutex);
    baseUrl = wavUrlBasis;
    if(baseUrl.back() != '/')
        baseUrl.push_back('/');
    initialized = true;
    return TRUE;
}

void DestroyWavIntHttp()
{
    std::lock_guard<std::mutex> lock(downloadMutex);
    initialized = false;
    baseUrl.clear();
    DWORD discarded = 0;
    downloadQueue.TotalPop(pendingDownloads.data(), discarded);
}

int WavIntHttpPush(char* remainderUrl)
{
    if(IsErrorWinIntThread() || !remainderUrl)
        return FALSE;

    const std::size_t length = strnlen(remainderUrl, sizeof(SWavDownUrl::szRemainderUrl));
    if(length == 0 || length >= sizeof(SWavDownUrl::szRemainderUrl))
        return FALSE;

    SWavDownUrl request{};
    std::memcpy(request.szRemainderUrl, remainderUrl, length);
    request.szRemainderUrl[length] = 0;

    std::lock_guard<std::mutex> lock(downloadMutex);
    if(!initialized)
        return FALSE;
    return downloadQueue.Push(request);
}

void MainWavIntHttp()
{
    if(IsErrorWinIntThread())
        return;

    DWORD count = 0;
    {
        std::lock_guard<std::mutex> lock(downloadMutex);
        if(!initialized)
            return;
        downloadQueue.TotalPop(pendingDownloads.data(), count);
    }

    for(DWORD index = 0; index < count; ++index)
    {
        if(!DownloadAndExtract(pendingDownloads[index]))
        {
            ErrorWinIntThread();
            return;
        }
    }
}
