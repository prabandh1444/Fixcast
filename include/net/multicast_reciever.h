#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <stdexcept>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <string>

#include <FIX/fix_message.h>
#include <net/packet.h>

namespace net {

class MulticastReceiver 
{
public:
    MulticastReceiver(const char* group, std::uint16_t port) 
    {
        fd_ = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);

        int rcvbuf = 16 * 1024 * 1024; // send 16MB reciever buffer, override linux default 220KB.
        if(setsockopt(fd_, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf))!=0)
        {
            close(fd_);
            throw std::runtime_error("Unable to set recieve buff of 16MB");
        }
        int busy_poll_us = 50; // Use busy poll instead of waiting for NIC Interrupt.
        setsockopt(fd_, SOL_SOCKET, SO_BUSY_POLL, &busy_poll_us, sizeof(busy_poll_us));
    
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        inet_pton(AF_INET, group, &addr.sin_addr);
        if(bind(fd_, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) != 0)
        {
            close(fd_);
            throw std::runtime_error("Unable to bind socket");
        }
        
        ip_mreq mreq{};
        mreq.imr_multiaddr = addr.sin_addr;
        inet_pton(AF_INET, net::DEFAULT_INTERFACE_IP, &mreq.imr_interface);
        if(setsockopt(fd_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) != 0)
        {
            close(fd_);
            throw std::runtime_error("Unable to add to multicast group");
        }
        setup();
    }

    void setup()
    {
        // Set up iovec and msghdr for reccmmsg
        for(size_t i=0; i<kBatchSize; i++)
        {
            // where ith message starts and size
            iovs_[i].iov_base = slots_[i].data;
            iovs_[i].iov_len = kSlotSize;

            msgs_[i] = {};
            msgs_[i].msg_hdr.msg_iov = &iovs_[i];
            msgs_[i].msg_hdr.msg_iovlen = 1;
        }
    }

    template <typename Func>
    void poll(Func &&f) 
    {
        for(;;)
        {
            int n = recvmmsg(fd_, msgs_, kBatchSize, MSG_DONTWAIT, nullptr);
            if(n<=0) continue;
            for(int i=0; i<n; i++)
            {
                f(slots_[i].data, msgs_[i].msg_len);
                if(reinterpret_cast<fix::FIXHeader*>(&slots_[i].data)->flags 
                    == fix::flags::EndOfSession) [[unlikely]] return;
            }
        }
    }

    // This is normal recieve, needed for unittests
    int receive(char* buf, std::size_t cap) 
    {
        return static_cast<int>(::recv(fd_, buf, cap, MSG_DONTWAIT));
    }

    ~MulticastReceiver() 
    {
        if (fd_ >= 0) close(fd_);
    }

public:
    struct Slot
    {
        alignas(64) char data[kSlotSize];
    };
private:
    int fd_ = -1;
    Slot slots_[kBatchSize];
    iovec iovs_[kBatchSize];
    mmsghdr msgs_[kBatchSize];
};

}  // namespace net