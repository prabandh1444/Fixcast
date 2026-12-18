#pragma once

#include <cstdlib>
#include <cstdint>

namespace fix
{
    struct FIXHeader // 24B of header
    {
        uint64_t seq = UINT64_MAX;       // seqno of first FIX message
        uint16_t count = 0;     // number of FIX messages in this datagram
        uint16_t flags = 0;     // 0, or flags::EndOfSession
        uint32_t _pad;      // padding for send_ns
        uint64_t send_ns;   // sender's steady_clock in ns just before sending
    };

    constexpr size_t kHeaderSize = sizeof(FIXHeader);

    namespace flags 
    {
        constexpr uint16_t EndOfSession = 1;
    } 

    constexpr size_t kMaxMessageSize = 200;

    constexpr char SOH = '\x01';

    constexpr uint16_t MOD = (1<<8);
}