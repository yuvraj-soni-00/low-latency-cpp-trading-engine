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
        Replay,
        Best,
        Book
    };

    struct Command{
        Commandtype commandtype{Commandtype::Help};
        ReportingMode reporting{ReportingMode::Summary};

        Order order{};
        OrderId orderId{};
        std::size_t order_count{};
        std::size_t depth{};
        std::string file_path;
    };

    struct Parseresult{
        bool success{false};

        Command command{};
        std::string error{};
    };

    Parseresult parse_command(const std::string& cmd);

}

