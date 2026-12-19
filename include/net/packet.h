#pragma once

#include <cstdint>
#include <cstring>
#include <string>

namespace net
{
    const char* DEFAULT_INTERFACE_IP {"127.0.0.1"};
    constexpr std::size_t kMaxDatagram = 1400;
};