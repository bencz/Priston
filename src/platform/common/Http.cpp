#include "platform/Http.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <string>

#include <curl/curl.h>

namespace Priston::Platform
{
namespace
{
class CurlRuntime
{
public:
    CurlRuntime()
        : initialized_(curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK)
    {
    }

    ~CurlRuntime()
    {
        if(initialized_)
            curl_global_cleanup();
    }

    bool IsInitialized() const { return initialized_; }

private:
    bool initialized_;
};

struct WriteTarget
{
    unsigned char* output;
    std::size_t capacity;
    std::size_t size;
    bool overflow;
};

std::size_t WriteBody(char* data, std::size_t elementSize,
                      std::size_t elementCount, void* userData)
{
    WriteTarget& target = *static_cast<WriteTarget*>(userData);
    if(elementSize != 0 && elementCount > static_cast<std::size_t>(-1) / elementSize)
    {
        target.overflow = true;
        return 0;
    }

    const std::size_t byteCount = elementSize * elementCount;
    if(byteCount > target.capacity - target.size)
    {
        target.overflow = true;
        return 0;
    }

    std::memcpy(target.output + target.size, data, byteCount);
    target.size += byteCount;
    return byteCount;
}
}

HttpResult HttpGet(std::string_view url, void* output, std::size_t capacity,
                   std::chrono::milliseconds timeout)
{
    if(url.empty() || output == nullptr || capacity == 0 || timeout.count() <= 0)
        return {HttpStatus::InvalidArgument, 0, 0};

    static CurlRuntime runtime;
    if(!runtime.IsInitialized())
        return {HttpStatus::TransportError, 0, 0};

    CURL* request = curl_easy_init();
    if(!request)
        return {HttpStatus::TransportError, 0, 0};

    const std::string ownedUrl(url);
    WriteTarget target {static_cast<unsigned char*>(output), capacity, 0, false};
    curl_easy_setopt(request, CURLOPT_URL, ownedUrl.c_str());
    curl_easy_setopt(request, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(request, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(request, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(request, CURLOPT_CONNECTTIMEOUT_MS,
                     static_cast<long>(timeout.count()));
    curl_easy_setopt(request, CURLOPT_TIMEOUT_MS, static_cast<long>(timeout.count()));
    curl_easy_setopt(request, CURLOPT_USERAGENT, "PristonTale/15.12.2");
    curl_easy_setopt(request, CURLOPT_WRITEFUNCTION, &WriteBody);
    curl_easy_setopt(request, CURLOPT_WRITEDATA, &target);

    const CURLcode result = curl_easy_perform(request);
    long responseCode = 0;
    curl_easy_getinfo(request, CURLINFO_RESPONSE_CODE, &responseCode);
    curl_easy_cleanup(request);

    if(target.overflow)
        return {HttpStatus::ResponseTooLarge, target.size, responseCode};
    if(result != CURLE_OK)
        return {HttpStatus::TransportError, target.size, responseCode};
    return {HttpStatus::Success, target.size, responseCode};
}
}
