#pragma once

#include <cstdint>
#include <cstring>
#include <string>

namespace net
{
    const char* DEFAULT_INTERFACE_IP {"127.0.0.1"};
    constexpr std::size_t kMaxDatagram = 1400;
    constexpr std::size_t kBatchSize = 16;
    constexpr std::size_t kSlotSize  = 1600; // nearest 64B alligned size greater than kMaxDatagram
};