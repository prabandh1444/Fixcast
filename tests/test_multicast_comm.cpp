#include <gtest/gtest.h>
#include <cstdint>
#include <thread>

#include <net/multicast_sender.h>
#include <net/multicast_reciever.h>
#include <net/packet.h>

#include <vector>
#include <iostream>

constexpr const char* multicast_ip = "239.1.1.1";
constexpr uint16_t port = 30001;

// Basic Roundtrip testing
TEST(MULTICAST, RTTesting) 
{
    const char* input = "To live is to risk it all, otherwise you are just an inert chunk of"
                        "randomly assembled molecules drifting wherever the universe blows you";
    size_t expected_len = strlen(input);
    std::vector<char> out(1<<20);
    net::MulticastSender sender(multicast_ip, port);
    // Reciever needs to add itself to the group before the sender starts sending on the 
    // multicast
    net::MulticastReceiver reciever(multicast_ip, port);
    std::thread sender_t([&] {
        ASSERT_TRUE(sender.send(input, expected_len));
    });

    std::thread reciever_t([&] {
        size_t cursor = 0;
        char rec_buff[net::kMaxDatagram+1];
        for(;;)
        {
            size_t rbytes = reciever.receive(rec_buff, net::kMaxDatagram+1);
            std::memcpy(out.data()+cursor, rec_buff, rbytes);
            cursor += rbytes;
            if(cursor==expected_len) break;
        }
        EXPECT_EQ(std::memcmp(out.data(), input, expected_len), 0);

    });

    sender_t.join();
    reciever_t.join();
}
