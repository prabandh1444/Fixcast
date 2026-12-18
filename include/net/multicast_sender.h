#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

#include <net/packet.h>

namespace net 
{

// Sends UDP datagrams to an IPv4 multicast group.
class MulticastSender 
{
public:
    MulticastSender(const char* group, std::uint16_t port)
    {
        fd_ = socket(AF_INET, SOCK_DGRAM, 0);

        dest_.sin_family = AF_INET;
        dest_.sin_port = htons(port);
        inet_pton(AF_INET, group, &dest_.sin_addr);

        in_addr iface{};
        inet_pton(AF_INET, net::DEFAULT_INTERFACE_IP, &iface);
        if (fd_ < 0) throw std::runtime_error("socket error");
        char ttl_byte = 0;  // 0 = never leaves this host
        char loop = 1;      // deliver to local listeners
        const int sndbuf = 4 << 20;
        if (setsockopt(fd_, IPPROTO_IP, IP_MULTICAST_IF, &iface, sizeof(iface)) != 0)
        {
            close(fd_);
            throw std::runtime_error("Unable to set default interface for communication");
        }
        if (setsockopt(fd_, IPPROTO_IP, IP_MULTICAST_TTL, &ttl_byte, sizeof(ttl_byte)) != 0)
        {
            close(fd_);
            throw std::runtime_error("Unable to set default interface for communication");
        }
        if (setsockopt(fd_, IPPROTO_IP, IP_MULTICAST_LOOP, &loop, sizeof(loop)) != 0)
        {
            close(fd_);
            throw std::runtime_error("Unable to set default interface for communication");
        }
        if (setsockopt(fd_, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof(sndbuf)) != 0)
        {
            close(fd_);
            throw std::runtime_error("Unable to set default interface for communication");
        }
    }
    // Sends one datagram.
    bool send(const void* data, std::size_t len) 
    {
        size_t n = sendto(fd_, data, len, 0, reinterpret_cast<const sockaddr*>(&dest_), sizeof(dest_));
        return n==len;
    }

    ~MulticastSender() 
    {
        if(fd_ >= 0) close(fd_);
    }

private:
    int fd_ = -1;
    sockaddr_in dest_{};
};

}  // namespace net