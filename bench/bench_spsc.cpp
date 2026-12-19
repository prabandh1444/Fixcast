#include <benchmark/benchmark.h>

#include <cstdint>

#include <common/spsc.h>
#include <common/core_utils.h>

namespace {

// 1. Sustained Throughput (items/sec)
static void BM_SpscThroughput(benchmark::State& state) 
{
    static common::RingBuffer<uint64_t> q(1024);

    if (state.thread_index() == 0) 
    {
        common::pin_thread(0); 
        std::uint64_t seq = 0;
        for (auto _ : state) 
        {
            while (!q.push(seq)) {}
            ++seq;
        }
    } 
    else 
    {
        common::pin_thread(1);
        std::uint64_t out = 0;
        for (auto _ : state) 
        {
            while (!q.pop(out)) {}
            benchmark::DoNotOptimize(out);
        }
        state.SetItemsProcessed(state.iterations());
    }
}
BENCHMARK(BM_SpscThroughput)
    ->Threads(2)
    ->UseRealTime();
}  // namespace
/*
***WARNING*** CPU scaling is enabled, the benchmark real time measurements may be noisy and will incur extra overhead.
------------------------------------------------------------------------------------------------
Benchmark                                      Time             CPU   Iterations UserCounters...
------------------------------------------------------------------------------------------------
BM_SpscThroughput/real_time/threads:2       29.6 ns         29.6 ns     24248040 items_per_second=16.8748M/s
*/