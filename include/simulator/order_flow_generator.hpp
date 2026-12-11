#pragma once
#include "order.hpp"
#include <random>
#include <cstdint> 
namespace trading::simulator{
    struct OrderFlowConfig {
        Price reference_price{100};

        int min_offset{-2};
        int max_offset{2};

        Quantity min_quantity{1};
        Quantity max_quantity{100};

        double buy_prob{0.5};

        OrderId starting_Id{1001};

        std::uint64_t seed{42};
    };

    class OrderFlowGenerator{
        OrderFlowConfig config_;
        std::mt19937_64 rng_;
        OrderId next_Id_;
        bool id_exhausted{false};

        public:
        explicit OrderFlowGenerator(const OrderFlowConfig& con);
        Order generate_order();
    };


}

