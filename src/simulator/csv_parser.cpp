#include "csv_parser.hpp"
#include <fstream>

namespace trading::simulator {

    constexpr std::string_view CSV_HEADER =
    "sequence,timestamp_ns,event,order_id,side,price,quantity";

    std::array<std::string_view, 7> CsvParser::split_csv(std::string_view line) {
        std::array<std::string_view, 7> fields{};
        std::size_t start = 0;

        for (std::size_t i = 0; i < fields.size() - 1; i++) {

            auto pos = line.find(',', start);

            if (pos == std::string_view::npos) {
                throw std::invalid_argument("Too few CSV fields");
            }

            fields[i] = line.substr(start, pos - start);

            start = pos + 1;
        }

        if (line.find(',', start) != std::string_view::npos) {
            throw std::invalid_argument("Too many CSV fields");
        }

        fields.back() = line.substr(start);

        return fields;
    }

    template <typename T>
    T CsvParser::parse_integer(std::string_view num){

        if (num.empty()) {
            throw std::invalid_argument("Empty integer field");
        }

        T value{};

        const char* end = num.data() + num.size();

        auto result = std::from_chars(
            num.data(),
            end,
            value
        );

        if (result.ec == std::errc::result_out_of_range) {
            throw std::out_of_range("Integer field overflow");
        }

        if (result.ec != std::errc{} || result.ptr != end) {
            throw std::invalid_argument("Invalid integer field");
        }

        return value;
    }

    MarketEvent CsvParser::parse_event(std::string_view line){
        const auto fields = split_csv(line);

        const auto sequence =
            parse_integer<std::uint64_t>(fields[0]);

        const auto timestamp =
            parse_integer<std::uint64_t>(fields[1]);

        const auto order_id =
            parse_integer<OrderId>(fields[3]);


        // ADD event

        if (fields[2] == "ADD") {

            Order order{};

            order.orderid = order_id;

            if (fields[4] == "BUY") {
                order.side = Side::Buy;
            }
            else if (fields[4] == "SELL") {
                order.side = Side::Sell;
            }
            else {
                throw std::invalid_argument("Invalid order side");
            }

            order.price = parse_integer<Price>(fields[5]);

            order.quantity = parse_integer<Quantity>(fields[6]);

            return MarketEvent{
                sequence,
                timestamp,
                AddEvent{order}
            };
        }


        // CANCEL event

        if (fields[2] == "CANCEL") {

            if (!fields[4].empty() ||
                !fields[5].empty() ||
                !fields[6].empty()) {

                throw std::invalid_argument(
                    "CANCEL event must not contain side, price or quantity"
                );
            }

            return MarketEvent{
                sequence,
                timestamp,
                CancelEvent{order_id}
            };
        }

        throw std::invalid_argument("Unknown market event type");

    }

    std::vector<MarketEvent> CsvParser::load_csv(const std::filesystem::path& path){
        
        std::ifstream file(path);

        if (!file.is_open()) {
            throw std::runtime_error("Unable to open CSV file");
        }

        std::string line;

        // Read and validate header
        if (!std::getline(file, line)) {
            throw std::runtime_error("Unable to read CSV header");
        }

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (line != CSV_HEADER) {
            throw std::invalid_argument("CSV error at line 1: Invalid header");
        }

        std::vector<MarketEvent> events;
        std::size_t line_number = 1;

        while (std::getline(file, line)) {

            ++line_number;

            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            try {
                auto event = parse_event(line);

                // Validate sequence number
                const std::uint64_t expected_sequence =
                    events.size() + 1;

                if (event.sequence != expected_sequence) {
                    throw std::invalid_argument(
                        "Expected sequence " +
                        std::to_string(expected_sequence) +
                        ", received " +
                        std::to_string(event.sequence)
                    );
                }

                // Validate timestamp ordering
                if (!events.empty() &&
                    event.timestamp_ns < events.back().timestamp_ns) {

                    throw std::invalid_argument(
                        "Timestamp decreased from " +
                        std::to_string(events.back().timestamp_ns) +
                        " to " +
                        std::to_string(event.timestamp_ns)
                    );
                }

                events.push_back(event);
            }
            catch (const std::logic_error& e) {
                throw std::runtime_error(
                    "CSV error at line " +
                    std::to_string(line_number) +
                    ": " + e.what()
                );
            }
        }

        // Check for unexpected file-reading errors
        if (file.bad() || !file.eof()) {
            throw std::runtime_error(
                "Error while reading CSV file after line " +
                std::to_string(line_number)
            );
        }

        return events;
    }
}