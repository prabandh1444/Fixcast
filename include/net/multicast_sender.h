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

#include <packet.h>

namespace net 
{

// Sends UDP datagrams to an IPv4 multicast group.
class MulticastSender 
{
public:
    MulticastSender(const std::string& group, std::uint16_t port)
    {
        dest_.sin_family = AF_INET;
        dest_.sin_port = htons(port);
        // Multicast address should be `1110*.*.*.*`
        if (inet_pton(AF_INET, group.c_str(), &dest_.sin_addr) != 1 ||
            (ntohl(dest_.sin_addr.s_addr) & 0xF0000000u) != 0xE0000000u)
            throw std::invalid_argument("not an IPv4 multicast group (224.0.0.0/4): " + group);
        in_addr iface{};
        if (inet_pton(AF_INET, net::DEFAULT_INTERFACE_IP, &iface) != 1)
            throw std::invalid_argument("not an IPv4 address");

        fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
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
        size_t n = ::sendto(fd_, data, len, 0, reinterpret_cast<const sockaddr*>(&dest_), sizeof(dest_));
        return n==len;
    }

    ~MulticastSender() 
    {
        close(fd_);
    }

private:
    int fd_ = -1;
    sockaddr_in dest_{};
};

}  // namespace net