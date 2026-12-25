#pragma once

#include <cstdint> 

namespace feed{

struct ParsedOrder
{
    char     msg_type;    // 'D', '8', 'F', 'G'
    int8_t   side;        // 1=Buy, 2=Sell
    uint32_t symbol_id;   // our local id to the ticker
    int64_t  timestamp;   // tag 52: nanoseconds from epoch
    int64_t  price;       // price * 100000000 (8 decimal places)
    int64_t  quantity;
    bool     valid;       // false if checksum failed
};
}