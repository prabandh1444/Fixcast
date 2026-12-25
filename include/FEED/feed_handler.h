#pragma once

#include <common/spsc.h>
#include <net/multicast_reciever.h>
#include <FIX/fix_parser.h>
#include <FEED/parser_message.h>

using Queue = common::RingBuffer<feed::ParsedOrder>;

namespace feed{

class FeedHandler
{

private:
    Queue &queue_;
    net::MulticastReceiver reciever_;

};
}