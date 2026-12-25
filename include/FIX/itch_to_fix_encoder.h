#pragma once

#include <cstdint>
#include <vector>
#include <cstring>
#include <string>

#include <FIX/fix_message.h>

#include <ITCH/itch_message.h>

#include <common/core_utils.h>
#include <common/spsc.h>

#include <net/packet.h>
#include <net/multicast_sender.h>

namespace fix
{

class ITCH2FIXEncoder
{
public:
    ITCH2FIXEncoder() : seqNo(0), cursor_(kHeaderSize), maxSize_(net::kMaxDatagram), buf_(maxSize_), header_() {}
    
    uint16_t encode(itch::ITCHMessage &out)
    {
        if(cursor_ + kMaxMessageSize > maxSize_ || out.type==itch::type::end) 
        {
            prepare_header(out.type==itch::type::end);
            return 0;
        }
        size_t written = 0;
        auto* ptr = &buf_[cursor_];
        // Fill in body len with written later
        const char* idempodent = "8=FIX.4.4\0019=000\00135=X\00149=SIM\00156=FEED\001";
        size_t id_len = strlen(idempodent);
        std::memcpy(ptr+written, idempodent, id_len);
        written += id_len;
        // Timestamp 
        std::string epoch_ts = std::to_string(out.timestamp);
        epoch_ts = "52=" + epoch_ts + "\x01";
        std::memcpy(ptr+written, epoch_ts.data(), epoch_ts.length());
        written += epoch_ts.length();
        // Seq No
        header_.seq = std::min(seqNo, header_.seq);
        std::string seqno = std::to_string(seqNo++);
        seqno = "34=" + seqno + "\x01";
        std::memcpy(ptr+written, seqno.data(), seqno.length());
        written += seqno.length();
        // Entry count
        header_.count++;
        std::memcpy(ptr+written, "268=1\x01", 6);
        written += 6;
        // Action
        std::string action = std::to_string(out.action-'0');
        action = "279=" + action + "\x01";
        std::memcpy(ptr+written, action.data(), action.length());
        written += action.length();
        // Type
        std::string type = std::to_string(out.type-'0');
        if(type != "255")
        {
             type = "269=" + type + "\x01";
            std::memcpy(ptr+written, type.data(), type.length());
            written += type.length();
        }
        // orderid
        std::string oid = std::to_string(out.order_id);
        oid = "278=" + oid + "\x01";
        std::memcpy(ptr+written, oid.data(), oid.length());
        written += oid.length();
        // symbol id
        std::string symbolid = std::to_string(out.symbol_id);
        symbolid = "48=" + symbolid + "\x01";
        std::memcpy(ptr+written, symbolid.data(), symbolid.length());
        written += symbolid.length();
        // price
        std::string price = std::to_string(out.price);
        if(price != "0")
        {
            price = "270=" + price + "\x01";
            std::memcpy(ptr+written, price.data(), price.length());
            written += price.length();
        }
        // qty
        std::string qty = std::to_string(out.qty);
        if(qty != "0")
        {
            qty = "271=" + qty + "\x01";
            std::memcpy(ptr+written, qty.data(), qty.length());
            written += qty.length();
        }
        // checksum
        std::memcpy(ptr+written, "10=000\x01", 7);
        written += 7;

        // backfill bodylen and checksum
        int body_len = written-23;
        ptr[12] = '0' + (body_len / 100) % 10;
        ptr[13] = '0' + (body_len / 10) % 10;
        ptr[14] = '0' + (body_len % 10);
        size_t checksum = 0;
        for(size_t i=0;i<written-7;i++) checksum = (checksum+ptr[i])&(fix::MOD-1);
        // std::memcpy(ptr+written-4, std::to_string(checksum).data(), 3);
        ptr[written-4] = '0' + (checksum / 100) % 10;
        ptr[written-3] = '0' + (checksum / 10) % 10;
        ptr[written-2] = '0' + (checksum % 10);

        cursor_ += written;
        return written;
    }

    void prepare_header(bool end)
    {
        if(end) header_.flags = fix::flags::EndOfSession;
        std::memcpy(buf_.data(), &header_, fix::kHeaderSize);
    }

    void reset()
    {
        header_ = FIXHeader{};
        cursor_ = kHeaderSize;
    }

    void* get_buf()
    {
        return static_cast<void*>(buf_.data());
    }

    size_t get_size() const
    {
        return cursor_;
    }

    bool is_end_flag_set() const
    {
        return static_cast<bool>(header_.flags);
    }

    fix::FIXHeader& get_header() {return header_;}
private:
    size_t seqNo;
    size_t cursor_;
    size_t maxSize_;
    std::vector<uint8_t> buf_;
    fix::FIXHeader header_;
};


class FIXPublisher
{
public:
    FIXPublisher(const char* group, uint16_t port, common::RingBuffer<itch::ITCHMessage> &queue) 
        : sender_(group, port), queue_(queue) {}
    void run()
    {
        itch::ITCHMessage out;
        for(;;)
        {
            while(!queue_.pop(out));
            if(encoder_.encode(out)==0)
            {
                // Time to flush
                encoder_.get_header().send_ns = common::time_now_ns();
                sender_.send(encoder_.get_buf(), encoder_.get_size());
                if(encoder_.is_end_flag_set()) break;
                encoder_.reset(); encoder_.encode(out);
            }
        }
    }


private:
    net::MulticastSender sender_;
    common::RingBuffer<itch::ITCHMessage> &queue_;
    ITCH2FIXEncoder encoder_;
};
}