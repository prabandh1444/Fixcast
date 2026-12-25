#pragma once

#include <cstdint>
#include <cstdio>
#include <cstddef>
#include <vector>
#include <memory>
#include <cstring>

#include "immintrin.h"

#include <FIX/fix_message.h>
#include <FIX/symbol_registry.h>
#include <FEED/parser_message.h>
#include <common/stream.h>
#include <common/spsc.h>

using Queue = common::RingBuffer<feed::ParsedOrder>;

namespace fix
{

constexpr uint32_t tag_shl8(char a, char b, char c) 
{
    return (static_cast<uint32_t>(static_cast<uint8_t>(SOH)))
        | (static_cast<uint32_t>(static_cast<uint8_t>(a)) << 8)
        | (static_cast<uint32_t>(static_cast<uint8_t>(b)) << 16)
        | (static_cast<uint32_t>(static_cast<uint8_t>(c)) << 24);
}

class FixParser 
{
public: 
    FixParser(const char* filepath, Queue& queue) : queue_(queue)
    {
        lookup_.resize(PHF_SIZE);
        power_.resize(MAX_POWER+1, 1);
        for(size_t i=1; i<=MAX_POWER; i++) power_[i] = power_[i-1]*10;
        std::vector<uint8_t> seen(PHF_SIZE, UINT8_MAX);
        uint8_t gen = 0; seed_ = 0;
        SymbolRegistry registry = load_symbols(fix::symbol_filepath);
        for(;;)
        {
            bool ok = true;
            for (const auto [_, symbol] : registry.locate_to_sym) 
            {
                uint64_t k=0;
                std::memcpy(&k, symbol.data(), symbol.length());
                uint8_t idx = common::hash_64(k, seed_, fix::PHF_SIZE);
                if(seen[idx]==gen)
                {
                    ok = false; break;
                }
                seen[idx] = gen;
            }
            if(!ok) 
            {
                seed_++; gen++;
            }
            else break;
        }

        for (const auto [_, symbol] : registry.locate_to_sym) 
        {
            uint64_t k=0;
            std::memcpy(&k, symbol.data(), symbol.length());
            uint8_t idx = common::hash_64(k, seed_, PHF_SIZE);
            lookup_[idx].ticker_ = k;
            lookup_[idx].local_id_ = registry.sym_to_local_id[symbol];
        }
    }

    void parse(char* data, size_t len)
    {
        size_t pos = 0; uint8_t csum = 0;
        feed::ParsedOrder p{}; size_t next_msg_start = 0;
        size_t rstart = 21;
        __m256i soh1 = _mm256_set1_epi8(SOH);
        __m256i soh2 = _mm256_set1_epi8(SOH);

        __m256i v0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&data[rstart]));
        __m256i v1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&data[rstart + 32]));
        uint32_t m0 = static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_cmpeq_epi8(v0, soh1)));
        uint32_t m1 = static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_cmpeq_epi8(v1, soh2)));
        uint64_t mask_soh = static_cast<uint64_t>(m0) | (static_cast<uint64_t>(m1) << 32);

        uint32_t fields = 0; // 10, 35, 38, 44, 52, 54, 55
        uint32_t body_len = (data[pos+12]-'0')*100 + (data[pos+13]-'0')*10 + data[pos+14]-'0';
        uint32_t cstart = pos + 19 + body_len;
        csum = common::fix_checksum_avx2(&data[pos], body_len+16);
        uint8_t exsum = (data[cstart]-'0')*100 + (data[cstart+1]-'0')*10 + data[cstart+2]-'0';
        fields |= (1<<0);  fields |= (1<<1);
        p.valid = (csum==exsum); p.msg_type = data[pos+19];
        next_msg_start = cstart + 4; pos = next_msg_start + 21;

        while(pos<len)
        {
            if(fields == (1<<7)-1) 
            {
                // we have parsed everything from current FIX message
                queue_.push(p); p = feed::ParsedOrder{};
                if(next_msg_start >= len) break;
                if(next_msg_start+21-rstart >= 64)
                {
                    rstart = next_msg_start+21;
                    v0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&data[rstart]));
                    v1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&data[rstart + 32]));
                    m0 = static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_cmpeq_epi8(v0, soh1)));
                    m1 = static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_cmpeq_epi8(v1, soh2)));
                    mask_soh = static_cast<uint64_t>(m0) | (static_cast<uint64_t>(m1) << 32);
                }
                mask_soh &= ~((1ull<<next_msg_start+21-rstart)-1);
                pos = next_msg_start; fields = 0;
                uint32_t body_len = (data[pos+12]-'0')*100 + (data[pos+13]-'0')*10 + data[pos+14]-'0';
                uint32_t cstart = pos + 19 + body_len;
                csum = common::fix_checksum_avx2(&data[pos], body_len+16);
                uint8_t exsum = (data[cstart]-'0')*100 + (data[cstart+1]-'0')*10 + data[cstart+2]-'0';
                fields |= (1<<0);  fields |= (1<<1);
                p.valid = (csum==exsum); p.msg_type = data[pos+19];
                pos = next_msg_start + 21;
                next_msg_start = cstart + 4;
            }
            while(mask_soh==0) [[unlikely]]
            {
                rstart += 64;
                v0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&data[rstart]));
                v1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(&data[rstart + 32]));
                m0 = static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_cmpeq_epi8(v0, soh1)));
                m1 = static_cast<uint32_t>(_mm256_movemask_epi8(_mm256_cmpeq_epi8(v1, soh2)));
                mask_soh = static_cast<uint64_t>(m0) | (static_cast<uint64_t>(m1) << 32);
            }
            size_t next_soh = std::countr_zero(mask_soh) + rstart;
            mask_soh = mask_soh & (mask_soh - 1);
            uint32_t tag = 0;
            std::memcpy(&tag, &data[pos-1], 4);
            pos = pos + 3;
            switch (tag)
            {
                case tag_shl8('5', '4', '='):
                {
                    p.side = data[pos] - '0';
                    fields |= (1<<5);
                    break;
                }
                case tag_shl8('5', '5', '='):
                {
                    uint64_t k=0;
                    std::memcpy(&k, &data[pos], 8);
                    uint64_t shift = (8-(next_soh-pos))*8;
                    k = (k<<shift)>>shift;
                    uint8_t idx = common::hash_64(k, seed_, fix::PHF_SIZE);
                    p.symbol_id = lookup_[idx].local_id_;
                    fields |= (1<<6);
                    break;
                }
                case tag_shl8('5', '2', '='):
                {
                    p.timestamp = parse_timestamp(&data[pos]);
                    fields |= (1<<4);
                    break;
                }
                case tag_shl8('4', '4', '='):
                {
                    size_t len1;
                    uint32_t whole = common::parse_uint32(&data[pos], DECIMAL, len1);
                    size_t len2 = next_soh - pos - len1-1;
                    uint32_t frac = common::parse_uint32(&data[pos+len1+1], len2);
                    p.price = whole * power_[8] + frac * power_[8-len2]; 
                    fields |= (1<<3);
                    break;
                }
                case tag_shl8('3', '8', '='):
                {
                    uint64_t qty = common::parse_uint64(&data[pos], next_soh-pos);
                    fields |= (1<<2);
                    p.quantity = qty;
                    break;
                }
                default:
                    break;
            }
            pos = next_soh + 1;
        }
}

    inline uint64_t days_since_epoch(int y, int m, int d) 
    {
        if (m <= 2) { y--; m += 12; }
        int64_t days = 365LL * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d - 719469;
        return days;
    }

    inline uint64_t parse_timestamp(const char* p)
    {

        // parse YYYYMMDD
        uint64_t cyymmdd;
        std::memcpy(&cyymmdd, p, 8);
        if(cyymmdd != yymmdd)
        {
            int year = 0, month = 0, day = 0;
            // YYYYMMDD
            for (int i = 0; i < 4; ++i) year = year * 10 + (p[i] - '0');
            for (int i = 4; i < 6; ++i) month = month * 10 + (p[i] - '0');
            for (int i = 6; i < 8; ++i) day = day * 10 + (p[i] - '0');
            epoch_yymmdd =  days_since_epoch(year, month, day) * 86400LL * 1'000'000'000LL;
            yymmdd = cyymmdd;
        }

        // HH:MM:SS
        int hour = (p[9] - '0') * 10 + (p[10] - '0');
        int min = (p[12] - '0') * 10 + (p[13] - '0');
        int secs = (p[15]-'0') * 10 + (p[16]-'0');
        int nsecs = 100*(p[18]-'0')+10*(p[19]-'0')+(p[20]-'0');
        uint64_t total_secs =hour * 3600LL + min * 60LL + secs;
        uint64_t ans = epoch_yymmdd + total_secs * 1'000'000'000LL + 1'000'000LL * nsecs;
        return ans;
    }

private:
    Queue &queue_;
    std::vector<fix::SymbolPayload> lookup_;
    std::vector<std::uint64_t> power_;
    uint8_t seed_;
};
}
