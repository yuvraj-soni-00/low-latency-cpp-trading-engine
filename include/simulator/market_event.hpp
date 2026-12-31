#pragma once
#include "order.hpp"
#include <variant>
#include <cstdint>

namespace trading::simulator{
    struct AddEvent{
        Order order;
    };
    struct CancelEvent{
        OrderId orderid;
    };
    using EventPayload = std::variant<AddEvent, CancelEvent>;

    struct MarketEvent{
        std::uint64_t sequence;
        std::uint64_t timestamp_ns;
        EventPayload payload;
    };
}