#include "order_book_reporter.hpp"
#include <iomanip>
#include <string>

namespace trading::simulator {

    Orderbookreporter::Orderbookreporter(std::ostream& o)
        : out_(o) {}
    std::optional<Price> Orderbookreporter::spread(
        const Orderbooksnapshot& snapshot) const {

        if (snapshot.asks.empty() || snapshot.bids.empty())
            return std::nullopt;

        return snapshot.asks.front().price
             - snapshot.bids.front().price;
    }

    std::optional<double> Orderbookreporter::midprice(
        const Orderbooksnapshot& snapshot) const {

        if (snapshot.asks.empty() || snapshot.bids.empty())
            return std::nullopt;

        double ask_price =
            static_cast<double>(snapshot.asks.front().price);

        double bid_price =
            static_cast<double>(snapshot.bids.front().price);

        return bid_price + (ask_price - bid_price) / 2.0;
    }

    void Orderbookreporter::report_market_metrics(
        const Orderbooksnapshot& snapshot) const {

        const auto s = spread(snapshot);
        const auto mp = midprice(snapshot);

        if (s)
            out_ << "Spread: " << *s << '\n';
        else
            out_ << "Spread: N/A\n";

        if (mp)
            out_ << "Mid-Price: " << *mp << '\n';
        else
            out_ << "Mid-Price: N/A\n";
    }

    void Orderbookreporter::report_snapshot(
        const Orderbooksnapshot& snapshot) const {

        constexpr int COLUMN_WIDTH = 21;
        constexpr int SIDE_WIDTH = COLUMN_WIDTH * 3;
        constexpr int TABLE_WIDTH = SIDE_WIDTH * 2 + 3;

        const auto original_flags = out_.flags();

        out_ << std::string(TABLE_WIDTH, '=') << '\n';
        out_ << "ORDER BOOK\n";
        out_ << std::string(TABLE_WIDTH, '=') << "\n\n";

        out_ << std::left
             << std::setw(SIDE_WIDTH) << "BIDS"
             << " | "
             << "ASKS\n\n";

        out_ << std::setw(COLUMN_WIDTH) << "PRICE"
             << std::setw(COLUMN_WIDTH) << "QTY"
             << std::setw(COLUMN_WIDTH) << "ORDERS"
             << " | "
             << std::setw(COLUMN_WIDTH) << "PRICE"
             << std::setw(COLUMN_WIDTH) << "QTY"
             << std::setw(COLUMN_WIDTH) << "ORDERS"
             << '\n';

        out_ << std::string(TABLE_WIDTH, '-') << '\n';

        auto bid_it = snapshot.bids.begin();
        auto ask_it = snapshot.asks.begin();

        while (bid_it != snapshot.bids.end() ||
               ask_it != snapshot.asks.end()) {

            if (bid_it != snapshot.bids.end()) {

                out_ << std::setw(COLUMN_WIDTH)
                     << bid_it->price
                     << std::setw(COLUMN_WIDTH)
                     << bid_it->total_quantity
                     << std::setw(COLUMN_WIDTH)
                     << bid_it->order_count;

                ++bid_it;
            }
            else {
                out_ << std::setw(SIDE_WIDTH) << "";
            }

            out_ << " | ";

            if (ask_it != snapshot.asks.end()) {

                out_ << std::setw(COLUMN_WIDTH)
                     << ask_it->price
                     << std::setw(COLUMN_WIDTH)
                     << ask_it->total_quantity
                     << std::setw(COLUMN_WIDTH)
                     << ask_it->order_count;

                ++ask_it;
            }

            out_ << '\n';
        }

        out_ << std::string(TABLE_WIDTH, '-') << "\n\n";

        out_.flags(original_flags);

        if (!snapshot.bids.empty())
            out_ << "Best Bid: "
                 << snapshot.bids.front().price << '\n';
        else
            out_ << "Best Bid: N/A\n";

        if (!snapshot.asks.empty())
            out_ << "Best Ask: "
                 << snapshot.asks.front().price << '\n';
        else
            out_ << "Best Ask: N/A\n";

        report_market_metrics(snapshot);

        out_ << std::string(TABLE_WIDTH, '=') << '\n';
    }

    void Orderbookreporter::report_best(
        const Orderbooksnapshot& snapshot) const {

        out_ << "=================== TOP OF BOOK ===================\n";

        if (!snapshot.bids.empty()) {

            const auto& bid = snapshot.bids.front();

            out_ << "Best Bid: " << bid.price
                 << " | Qty: " << bid.total_quantity
                 << " | Orders: " << bid.order_count
                 << '\n';
        }
        else {
            out_ << "Best Bid: N/A\n";
        }

        if (!snapshot.asks.empty()) {

            const auto& ask = snapshot.asks.front();

            out_ << "Best Ask: " << ask.price
                 << " | Qty: " << ask.total_quantity
                 << " | Orders: " << ask.order_count
                 << '\n';
        }
        else {
            out_ << "Best Ask: N/A\n";
        }

        report_market_metrics(snapshot);

        out_ << "===================================================\n";
    }
}