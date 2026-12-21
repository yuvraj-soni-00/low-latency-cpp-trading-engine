#pragma once

#include <vector>
#include <cstddef>
#include "types.hpp"

namespace trading{
    struct Pricelevel{
        Price price;
        Quantity total_quantity; 
        std::size_t order_count;

    };
    struct Orderbooksnapshot{
        std::vector<Pricelevel> bids;
        std::vector<Pricelevel> asks;
    };

}