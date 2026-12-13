#include <cstdint>
#include <vector>
#include <fix_message.h>
#include <net/packet.h>
#include <ITCH/itch_message.h>
#include <common/core_utils.h>
#include <cstring>
#include <string>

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
        // Timestamp 
        std::string epoch_ts = std::to_string(out.timestamp);
        epoch_ts = "52=" + epoch_ts + "\x01";
        std::memcpy(ptr+written, epoch_ts.data(), epoch_ts.length());
        written += epoch_ts.length();
        // Seq No
        header_.seq = std::min(seqNo, header_.seq);
        std::string seqno = std::to_string(seqNo++);
        seqno = "52=" + seqno + "\x01";
        std::memcpy(ptr+written, seqno.data(), seqno.length());
        written += seqno.length();
        // Entry count
        header_.count++;
        std::memcpy(ptr+written, "268=1\x01", 6);
        written += 6;
        // Action
        std::string action = std::to_string(out.action);
        action = "279=" + action + "\x01";
        std::memcpy(ptr+written, action.data(), action.length());
        written += action.length();
        // Type
        std::string type = std::to_string(out.type);
        if(type != "255")
        {
             type = "269=" + type + "\x01";
            std::memcpy(ptr+written, type.data(), type.length());
            written += type.length();
        }
        // orderid
        std::string oid = std::to_string(out.order_id);
        oid = "269=" + oid + "\x01";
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
        std::memcpy(ptr+12, std::to_string(written).data(), 3);
        size_t checksum = 0;
        for(size_t i=0;i<written;i++) checksum = (checksum+ptr[i])&(fix::MOD-1);
        std::memcpy(ptr+written-4, std::to_string(checksum).data(), 3);

        cursor_ += written;
        return written;
    }

    void prepare_header(bool end)
    {
        header_.send_ns = common::time_now_ns();
        if(end) header_.flags = fix::flags::EndOfSession;
        std::memcpy(buf_.data(), &header_, fix::kHeaderSize);
        header_ = FIXHeader{};
    }

private:
    size_t seqNo;
    size_t cursor_;
    size_t maxSize_;
    std::vector<uint8_t> buf_;
    fix::FIXHeader header_;
};


class FIXPublisher
{

};
}