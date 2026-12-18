#pragma once

#include <cstdint>
#include <cstddef>

namespace itch 
{

// Values for tag 279/
namespace action 
{
constexpr char add = '0';
constexpr char modify = '1';
constexpr char remove = '2';
}

// Values for tag 269.
namespace type 
{
constexpr char bid = '0';
constexpr char ask = '1';
constexpr char trade = '2';
constexpr char end = '3';
}

// Parsed itch message from binary feed
struct ITCHMessage 
{
    uint64_t order_id;       // 278
    uint64_t timestamp;      // 52 (nanosecs from epoch)
    uint32_t qty;            // 271
    uint32_t price;           // 270
    uint16_t symbol_id;       // 48 
    char type;               // 269
    char action;             // 279
};

}