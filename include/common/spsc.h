#pragma once

#include <cstdint>
#include <cstddef>
#include <mutex>
#include <vector>
#include <atomic>
#include <immintrin.h>

namespace common 
{

template <typename T>
class RingBuffer 
{
struct alignas(std::hardware_constructive_interference_size) Payload
{
    T m;
    std::atomic<size_t> seqNo = UINT64_MAX; 
};
public:
    explicit RingBuffer(size_t capacity) : buf_(capacity), capacity_(capacity) {}

    // Push a message (producer thread). Returns false if full.
    bool push(const T& msg)
    {
        if(writeptr_==cached_read_ptr_+capacity_) cached_read_ptr_ = readptr_.load(std::memory_order_acquire);
        if(writeptr_>=cached_read_ptr_+capacity_) 
        {
            return false;
        }
        _mm_prefetch(&buf_[(writeptr_+4)&(capacity_-1)], _MM_HINT_T0);
        buf_[writeptr_&(capacity_-1)].m = msg;
        buf_[writeptr_&(capacity_-1)].seqNo.store(writeptr_, std::memory_order_release); 
        writeptr_++;
        return true;
    }

    // Pop a message into out (consumer thread). Returns false if empty.
    bool pop(T& out)
    {
        size_t readptr = readptr_.load(std::memory_order_relaxed);
        if(readptr!=buf_[readptr&(capacity_-1)].seqNo.load(std::memory_order_acquire))
        {
            _mm_pause();
            return false;
        }
        out = buf_[readptr&(capacity_-1)].m;
        readptr_.store(readptr+1, std::memory_order_release);
        return true;
    }

    // Number of elements currently stored.
    size_t size() const {return (writeptr_-readptr_);}

private:
    std::vector<Payload> buf_;
    alignas(std::hardware_constructive_interference_size) std::atomic<size_t> readptr_ = 0;
    alignas(std::hardware_constructive_interference_size) size_t writeptr_ = 0;
    size_t cached_read_ptr_ = 0;
    alignas(std::hardware_constructive_interference_size) size_t capacity_;
};


} // namespace hftu
