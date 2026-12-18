#pragma once

#include <unordered_map>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <optional>

#include<common/spsc.h>
#include <common/stream.h>

#include<ITCH/itch_message.h>

namespace itch 
{
class ITCHParser
{
public:
    ITCHParser(common::RingBuffer<ITCHMessage>& queue, const std::string &date_yyyymmdd) 
    : queue_(queue), date_(date_yyyymmdd)
    {
        orders_.reserve(1 << 22);
    }

    // Reads the whole file. Each file record is a 2-byte big-endian header followed by the Payload.
    bool run(const char* filename) 
    {
        std::FILE* f = std::fopen(filename, "rb");
        if (f == nullptr) 
        {
            std::perror(filename);
            return false;
        }
        std::vector<char> io_buffer(1 << 20);
        std::setvbuf(f, io_buffer.data(), _IOFBF, io_buffer.size());

        // maximum 64KB ITCH messages (2^16-1).
        std::vector<std::uint8_t> msg(65535);
        std::uint8_t header[2];
        while (std::fread(header, 1, 2, f) == 2) 
        {
            // Parse the 2 byte header
            std::uint16_t len = common::read_u16(header);
            if (len == 0) continue;
            // Read the payload.
            if (std::fread(msg.data(), 1, len, f) != len) break;  // truncated last message.
            on_message(msg.data(), len);
        }
        std::fclose(f);
        ITCHMessage final = ITCHMessage{}; final.type = itch::type::end;
        queue_.push(final);
        return true;
    }

    // Expected length for the message type.
    uint16_t expected_length(char type) 
    {
        switch (type) 
        {
            case 'A': return 36;  // add order
            case 'F': return 40;  // add order with MPID
            case 'E': return 31;  // order executed
            case 'C': return 36;  // order executed with price
            case 'X': return 23;  // order cancel (partial)
            case 'D': return 19;  // order delete
            case 'U': return 35;  // order replace
            default:  return 0;
        }
    }

    // Main function
    void on_message(const uint8_t* p, uint16_t len)
    {
        char type = static_cast<char>(p[0]);
        uint16_t expected_len = expected_length(type);
        if(len<expected_len) 
        {
            // ill-formed entry
            return;
        }
        uint16_t symbol_id = common::read_u32(p+1);
        uint64_t ts = transform_time(common::read_u48(p+5));
        uint64_t order_id = common::read_u64(p+11);

        switch (type) 
        {
            case 'A':  // add order
            case 'F': return add_order(ts, order_id, symbol_id, static_cast<char>(common::read_u8(p+19)), common::read_u32(p+32), common::read_u32(p+20));  // add order with MPID
            case 'E': return trade(ts, order_id, symbol_id, common::read_u32(p+19));  // order executed
            case 'C': return trade(ts, order_id, symbol_id, common::read_u32(p+19), common::read_u32(p+32));  // order executed with price
            case 'X': return modify_order(ts, order_id, symbol_id, common::read_u32(p+19));  // order modify (doesn't loose FIFO position)
            case 'D': return cancel_order(ts, order_id, symbol_id);  // order delete
            case 'U': return replace_order(ts, symbol_id, order_id, common::read_u64(p+19), common::read_u32(p+27), common::read_u32(p+31));  // order replace (cancel + add)
            default:  return;
        }
    }

    // return epoch time, from ns from midnight
    uint64_t transform_time(uint64_t ns_since_midnight)
    {
        const int d = std::stoi(date_);
        int y = d / 10'000;
        const unsigned m = static_cast<unsigned>((d / 100) % 100);
        const unsigned day = static_cast<unsigned>(d % 100);

        // Howard Hinnant's civil-to-days algorithm (days since 1970-01-01 UTC)
        y -= (m <= 2) ? 1 : 0;
        const int era = (y >= 0 ? y : y - 399) / 400;
        const unsigned yoe = static_cast<unsigned>(y - era * 400);
        const unsigned doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + day - 1;
        const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        const int64_t days = static_cast<int64_t>(era) * 146'097 + static_cast<int64_t>(doe) - 719'468;

        return static_cast<uint64_t>(days) * 86'400'000'000'000ULL + ns_since_midnight;
    }   
    
    void add_order(uint64_t ts, uint64_t order_id, uint16_t symbol_id, char side, uint32_t price, uint32_t qty)
    {
        if(orders_.find(order_id)!=orders_.end()) return;
        orders_[order_id] = {price, qty, symbol_id, side};
        char type = side=='B' ?  itch::type::bid : itch::type::ask;
        ITCHMessage message = {order_id, ts, qty, price, symbol_id, type, itch::action::add};
        while (!queue_.push(message)) {} {}
    }

    void trade(uint64_t ts, uint64_t order_id, uint16_t symbol_id, uint32_t exec_qty, std::optional<uint32_t> exec_price = std::nullopt)
    {
        if(orders_.find(order_id)==orders_.end()) return;
        auto &order = orders_[order_id];
        uint32_t price = 0;
        if(exec_price)  price = *exec_price;
        else price = order.price;
        order.qty -= exec_qty;
        ITCHMessage message = {order_id, ts, exec_qty, price, symbol_id, itch::type::trade, (char)255};
        while (!queue_.push(message)) {}
    }

    void modify_order(uint64_t ts, uint64_t order_id, uint16_t symbol_id, uint32_t delta)
    {
        if(orders_.find(order_id)==orders_.end()) return;
        auto &order = orders_[order_id];
        order.qty -= delta;
        char type = order.side=='B' ?  itch::type::bid : itch::type::ask;
        ITCHMessage message = {order_id, ts, order.qty, order.price, symbol_id, type, itch::action::modify};
        while (!queue_.push(message)) {}
    }

    void cancel_order(uint64_t ts, uint64_t order_id, uint16_t symbol_id)
    {
        if(orders_.find(order_id)==orders_.end()) return;
        orders_.erase(order_id);
        ITCHMessage message = {order_id, ts, 0, 0, symbol_id, (char)255, itch::action::remove};
        while (!queue_.push(message)) {}
    }

    void replace_order(uint64_t ts, uint16_t symbol_id, uint64_t orig_id, uint64_t new_id, uint32_t new_qty, uint32_t new_price)
    {
        if(orders_.find(orig_id)==orders_.end()) return;
        if(orders_.find(new_id)!=orders_.end()) return;
        auto &order = orders_[orig_id];
        char type = order.side=='B' ?  itch::type::bid : itch::type::ask;
        ITCHMessage rem_message = {orig_id, ts, 0, 0, symbol_id, (char)255, itch::action::remove};
        while (!queue_.push(rem_message)) {}
        ITCHMessage new_message = {new_id, ts, new_qty, new_price, symbol_id, type, itch::action::add};
        while (!queue_.push(new_message)) {}
    }

private:
    struct Order // We maintain this to track the orders sent by the exchange,
    // This is needed to get side on delete or quantity on modify.
    {
        uint32_t price;
        uint32_t qty;
        uint16_t symbol_id;
        char side;
    };
    common::RingBuffer<ITCHMessage> &queue_;
    std::unordered_map<uint64_t, Order> orders_;
    std::string date_;
};
}