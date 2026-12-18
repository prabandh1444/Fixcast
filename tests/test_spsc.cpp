#include <gtest/gtest.h>
#include <cstdint>
#include <thread>
#include "common/spsc.h"

// Empty queue should fail on pop
TEST(SPSC, EmptyPopFails) 
{
    common::RingBuffer<int> q(4);
    int out = 0;
    EXPECT_FALSE(q.pop(out));
}

// Push elements more than the capacity of the queue
TEST(SPSC, WrapAround) 
{
    common::RingBuffer<int> q(4);
    int out = 0;

    for (int round = 0; round < 10; ++round) {
        EXPECT_TRUE(q.push(round * 10 + 1));
        EXPECT_TRUE(q.push(round * 10 + 2));
        ASSERT_TRUE(q.pop(out));
        EXPECT_EQ(out, round * 10 + 1);
        ASSERT_TRUE(q.pop(out));
        EXPECT_EQ(out, round * 10 + 2);
        EXPECT_FALSE(q.pop(out));
    }
}
// Two-thread stress test
TEST(SpscRing, ConcurrentOrderAndNoLoss) 
{
    constexpr std::uint64_t kCount = 5'000'000;
    common::RingBuffer<uint64_t> q(1024);

    std::thread producer([&] {
        for (std::uint64_t i = 0; i < kCount; i++) 
        {
            while (!q.push(i)) {}
        }
    });

    std::thread consumer([&] {
        std::uint64_t val = 0;
        for (std::uint64_t expected = 0; expected < kCount; expected++) 
        {
            while (!q.pop(val)) {}
            ASSERT_EQ(val, expected);
        }
    });

    producer.join();
    consumer.join();
}