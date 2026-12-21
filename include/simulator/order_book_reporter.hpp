#pragma once

#include <ostream>
#include <optional>
#include "order_book_snapshot.hpp"

namespace trading::simulator {

    class Orderbookreporter {

        std::ostream& out_;

        void report_market_metrics(
            const Orderbooksnapshot& snapshot) const;

    public:

        explicit Orderbookreporter(std::ostream& o);

        std::optional<Price> spread(
            const Orderbooksnapshot& snapshot) const;

        std::optional<double> midprice(
            const Orderbooksnapshot& snapshot) const;

        void report_snapshot(
            const Orderbooksnapshot& snapshot) const;

        void report_best(
            const Orderbooksnapshot& snapshot) const;
    };
}