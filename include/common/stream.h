#pragma once

#include <cstdint>

namespace common 
{
    uint8_t read_u8(const uint8_t* data) 
    {
        return data[0];
    }

    uint16_t read_u16(const uint8_t* data) 
    {
        return (static_cast<uint16_t>(data[0]) << 8) |
                static_cast<uint16_t>(data[1]);
    }

    uint32_t read_u32(const uint8_t* data) 
    {
        return (static_cast<uint32_t>(read_u16(data))<<16) |
                static_cast<uint32_t>(read_u16(&data[2]));
    }

    uint64_t read_u48(const uint8_t* data) 
    {
        return (static_cast<uint64_t>(read_u16(data))<<32) |
                static_cast<uint64_t>(read_u32(&data[2]));
    }

    uint64_t read_u64(const uint8_t* data) 
    {
        return (static_cast<uint64_t>(read_u32(data))<<32) |
            static_cast<uint64_t>(read_u16(&data[4]));
    }
}