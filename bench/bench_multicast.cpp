#include <benchmark/benchmark.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <thread>
#include <vector>

#include <FIX/fix_message.h>
#include <net/multicast_sender.h>
#include <net/multicast_reciever.h>
#include <net/packet.h>

#include <common/core_utils.h>

constexpr const char* multicast_ip = "239.1.1.1";
constexpr uint16_t port = 30001;
const char* filename = "/home/prabandh/Documents/Fixcast/bench/rick_and_morty.txt";

namespace {

static void BM_MulicastThroughput(benchmark::State& state) 
{
    constexpr size_t kHeaderSize = sizeof(fix::FIXHeader) + sizeof(uint64_t);
    constexpr size_t kMaxPayload = net::kMaxDatagram - kHeaderSize;
    constexpr size_t kRounds = 200;  // 26 pkts * 200 = 5,200 pkts aggregated
    const uint64_t pace_ns = static_cast<uint64_t>(state.range(0));

    std::FILE* f = std::fopen(filename, "rb");
    if (f == nullptr) 
    {
        std::perror(filename);
        throw std::runtime_error("Cant open file");
    }
    std::fseek(f, 0, SEEK_END);
    size_t fsize = static_cast<size_t>(std::ftell(f));
    std::rewind(f);
    std::vector<char> file_data(fsize);
    if(fsize > 0) std::fread(file_data.data(), 1, fsize, f);
    std::fclose(f);

    net::MulticastReceiver reciever(multicast_ip, port);
    net::MulticastSender sender(multicast_ip, port);

    std::vector<uint64_t> lats;
    lats.reserve(kRounds * (file_data.size() / kMaxPayload + 1));

    for(auto _ : state)
    {
        lats.clear();
        size_t recieved_packets = 0;
        size_t recieved_bytes = 0;

        std::atomic<bool> sender_ready{false};
        std::atomic<bool> go{false};
        std::atomic<bool> recv_done{false};

        std::thread sender_t([&] 
        {
            char ibuffer[net::kMaxDatagram];
            sender_ready.store(true, std::memory_order_release);
            while(!go.load(std::memory_order_acquire)) {}

            for(size_t r = 0; r < kRounds; r++)
            {
                for(size_t off = 0; off < file_data.size(); off += kMaxPayload)
                {
                    size_t chunk = std::min(kMaxPayload, file_data.size() - off);
                    fix::FIXHeader header{};
                    uint64_t send_ts = common::time_now_ns();

                    std::memcpy(ibuffer, &header, sizeof(fix::FIXHeader));
                    std::memcpy(ibuffer + sizeof(fix::FIXHeader), &send_ts, sizeof(uint64_t));
                    std::memcpy(ibuffer + kHeaderSize, file_data.data() + off, chunk);

                    sender.send(ibuffer, kHeaderSize + chunk);

                    if(pace_ns > 0)
                    {
                        while(common::time_now_ns() - send_ts < pace_ns) {}
                    }
                }
            }

            fix::FIXHeader end_hdr{};
            end_hdr.flags = fix::flags::EndOfSession;
            uint64_t last_end = 0;
            while(!recv_done.load(std::memory_order_acquire))
            {
                uint64_t now = common::time_now_ns();
                if(now - last_end >= 1'000'000ULL)
                {
                    sender.send(reinterpret_cast<const char*>(&end_hdr), sizeof(end_hdr));
                    last_end = now;
                }
            }
        });

        while(!sender_ready.load(std::memory_order_acquire)) {}
        uint64_t t_start = common::time_now_ns();
        go.store(true, std::memory_order_release);

        reciever.poll([&](const char* data, size_t len) 
        {
            if(len < sizeof(fix::FIXHeader)) return;
            const auto* hdr = reinterpret_cast<const fix::FIXHeader*>(data);
            if(hdr->flags == fix::flags::EndOfSession) [[unlikely]] return;
            if(len < kHeaderSize) return;

            uint64_t now = common::time_now_ns();
            uint64_t send_ts = 0;
            std::memcpy(&send_ts, data + sizeof(fix::FIXHeader), sizeof(uint64_t));

            lats.push_back((now > send_ts) ? (now - send_ts) : 0);
            recieved_packets++;
            recieved_bytes += len;
        });

        uint64_t t_end = common::time_now_ns();
        recv_done.store(true, std::memory_order_release);
        sender_t.join();

        state.SetIterationTime(static_cast<double>(t_end - t_start) * 1e-9);
        state.SetItemsProcessed(static_cast<int64_t>(recieved_packets));
        state.SetBytesProcessed(static_cast<int64_t>(recieved_bytes));

        if(!lats.empty())
        {
            std::sort(lats.begin(), lats.end());
            state.counters["p50_ns"] = static_cast<double>(lats[lats.size() / 2]);
            state.counters["p99_ns"] = static_cast<double>(lats[(lats.size() * 99) / 100]);
        }
    }
}

BENCHMARK(BM_MulicastThroughput)
    ->Arg(0)
    ->Arg(5000)
    ->UseManualTime()
    ->Iterations(1);

}  // namespace. Average comes around 2us for packet sent to recieved.