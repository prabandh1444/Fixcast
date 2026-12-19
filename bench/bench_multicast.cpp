#include <benchmark/benchmark.h>

#include <cstdint>
#include <vector>
#include <math.h>

#include <net/multicast_sender.h>
#include <net/multicast_reciever.h>
#include <net/packet.h>

#include <common/core_utils.h>

constexpr const char* multicast_ip = "239.1.1.1";
constexpr uint16_t port = 30001;
const char* filename = "/home/prabandh/Documents/Fixcast/bench/rick_and_morty.txt";

namespace {

// Sustained Throughput (items/sec)
static void BM_MulicastThroughput(benchmark::State& state) 
{
    struct BM_Header
    {
        uint64_t time_ns;
        size_t seqNo;
        bool end;
    };

    static std::atomic<size_t> seqNo = 0;
    if(state.thread_index()==0)
    {
        // Sender
        net::MulticastSender sender(multicast_ip, port);
        std::FILE* f = std::fopen(filename, "rb");
        if (f == nullptr) 
        {
            std::perror(filename);
            throw std::runtime_error("Cant open file");
        }
        std::vector<char> io_buffer(1 << 20);
        std::setvbuf(f, io_buffer.data(), _IOFBF, io_buffer.size());
        char ibuffer[net::kMaxDatagram];
        constexpr size_t kMaxpacketsize = net::kMaxDatagram - sizeof(BM_Header);
        for(auto _ : state)
        {
            seqNo.store(0);
            std::rewind(f);
            for(;;)
            {
                size_t remsize = std::fread(ibuffer+sizeof(BM_Header), 1, kMaxpacketsize, f);
                BM_Header header {};
                header.seqNo = seqNo++; header.time_ns = common::time_now_ns();
                header.end = remsize < kMaxpacketsize;
                std::memcpy(ibuffer, &header, sizeof(BM_Header));
                sender.send(ibuffer, remsize+sizeof(BM_Header));
                if(header.end) break;
            }
        }
        fclose(f);
    }
    else
    {
        net::MulticastReceiver reciever(multicast_ip, port);
        char obuffer[net::kMaxDatagram];
        for(auto _ : state)
        {
            size_t recieved_packets = 0; uint64_t iter_lat_ns = 0;
            for(;;)
            {
                int rbytes = reciever.receive(obuffer, net::kMaxDatagram);
                if(rbytes < 0 || (size_t)rbytes < sizeof(BM_Header))
                {
                    // packet is lost
                    continue;
                }
                BM_Header header{};
                std::memcpy(&header, obuffer, sizeof(BM_Header));
                iter_lat_ns += (common::time_now_ns() - header.time_ns);
                recieved_packets++;
                if(header.end) break;
            }
            state.SetIterationTime((static_cast<double>(iter_lat_ns) / recieved_packets) * 1e-9 * 2.0);
            state.SetItemsProcessed(recieved_packets);
            const double drop_pct = (static_cast<double>(seqNo - recieved_packets)*100)/(seqNo);
            state.counters["drop_pct"] = drop_pct;
        }
    }
}
BENCHMARK(BM_MulicastThroughput)
    ->Threads(2)
    ->UseManualTime()
    ->Iterations(1)
    ->Repetitions(5);
}  // namespace
