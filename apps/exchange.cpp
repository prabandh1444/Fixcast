#include <thread>
#include <stdexcept>

#include <common/spsc.h>

#include <ITCH/itch_message.h>
#include <ITCH/itch_parser.h>

#include <FIX/itch_to_fix_encoder.h>

#include "exchange_config.h"


using ItchQueue = common::RingBuffer<itch::ITCHMessage>;

int main() 
{
    ItchQueue queue(1ull<<20);
    std::thread parser ([&queue]
    {
        itch::ITCHParser itch_parser(queue, exchange::date);
        if(!itch_parser.run(exchange::itch_file)) 
        {
            std::runtime_error("Unable to parse ITCH file");
        }
    });

    std::thread publisher([&queue]
    {
        fix::FIXPublisher fix_publisher(exchange::multicast_ip, exchange::port, queue);
        fix_publisher.run();
    });

    parser.join();
    publisher.join();
}

