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

#include <net/packet.h>

namespace net {

class MulticastReceiver 
{
public:
    MulticastReceiver(const char* group, std::uint16_t port) 
    {
        fd_ = socket(AF_INET, SOCK_DGRAM, 0);
 
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        inet_pton(AF_INET, group, &addr.sin_addr);
        bind(fd_, reinterpret_cast<const sockaddr*>(&addr), sizeof addr);
 
        ip_mreq mreq{};
        mreq.imr_multiaddr = addr.sin_addr;
        inet_pton(AF_INET, net::DEFAULT_INTERFACE_IP, &mreq.imr_interface);
        if(setsockopt(fd_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) != 0)
        {
            close(fd_);
            throw std::runtime_error("Unable to add to multicast group");
        }
        timeval tv{};
        tv.tv_sec = 0;
        tv.tv_usec = 200'000;  // 200 ms
       if (setsockopt(fd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) != 0) 
       {
            close(fd_);
            throw std::runtime_error("Unable to set recb timeout");
        }
    }

    ~MulticastReceiver() 
    {
        if (fd_ >= 0) close(fd_);
    }

    int receive(char* buf, std::size_t cap) 
    {
        return static_cast<int>(recv(fd_, buf, cap, 0));
    }

private:
    int fd_ = -1;
};

}  // namespace net