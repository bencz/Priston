#pragma once

#include <chrono>
#include <cstddef>
#include <string_view>

namespace Priston::Platform
{
enum class HttpStatus
{
    Success,
    InvalidArgument,
    TransportError,
    ResponseTooLarge
};

struct HttpResult
{
    HttpStatus status = HttpStatus::TransportError;
    std::size_t bytesWritten = 0;
    long responseCode = 0;
};

// Downloads an HTTP response body into caller-owned storage. The result keeps
// the response length separate because several original callers consume
// binary clan-mark data that may contain zero bytes.
HttpResult HttpGet(std::string_view url, void* output, std::size_t capacity,
                   std::chrono::milliseconds timeout);
}
