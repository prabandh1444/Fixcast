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

    constexpr size_t kMaxMessageSize = 350;

    constexpr uint16_t MOD = (1<<8);

    static constexpr char SOH = '\x01';
    static constexpr char EQ  = '=';
    static constexpr char DECIMAL = '.';

    static constexpr size_t PHF_SIZE = (1ull<<8);
    static constexpr size_t MAX_POWER = 13;

    static uint64_t yymmdd = 0;
    static uint64_t epoch_yymmdd = 0;

    const char* symbol_filepath = "/home/prabandh/Documents/Fixcast/symbols.csv";

    struct SymbolPayload
    {
        uint64_t ticker_; // Ticker stored upto 6 bytes
        uint32_t local_id_; // This is the continous id we will be using to build orderbook
    };
}