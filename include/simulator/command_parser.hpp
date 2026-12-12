#pragma once
#include "order.hpp"
#include <cstddef>
#include <string>
namespace trading::simulator{
    enum class ReportingMode{
        Summary,
        Verbose
    };
    enum class Commandtype{
        PlaceOrder,
        CancelOrder,
        Help,
        Exit,
        Simulate,
    };

    struct Command{
        Commandtype commandtype{Commandtype::Help};
        ReportingMode reporting{ReportingMode::Summary};

        Order order{};
        OrderId orderId{};
        std::size_t order_count{};
    };

    struct Parseresult{
        bool success{false};

        Command command{};
        std::string error{};
    };

    Parseresult parse_command(const std::string& cmd);

}

