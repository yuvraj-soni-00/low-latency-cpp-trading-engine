#include "order_flow_generator.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace trading::simulator {

    namespace {

        // Safely calculate lhs + rhs without integer overflow.
        bool checked_add(Price lhs, Price rhs, Price& result) {

            const Price max_value = std::numeric_limits<Price>::max();
            const Price min_value = std::numeric_limits<Price>::min();

            if (rhs > 0 && lhs > max_value - rhs) {
                return false;
            }

            if (rhs < 0 && lhs < min_value - rhs) {
                return false;
            }

            result = lhs + rhs;
            return true;
        }


        // Validate the supplied configuration.
        bool is_valid_config(const OrderFlowConfig& config) {

            // Reference price must be positive and tick-aligned.
            if (config.reference_price <= 0 ||
                config.reference_price % TICK_SIZE != 0) {
                return false;
            }

            // Offset range must be valid.
            if (config.min_offset > config.max_offset) {
                return false;
            }

            // Quantity range must be valid.
            if (config.min_quantity == 0 ||
                config.max_quantity < config.min_quantity) {
                return false;
            }

            // Probability must be between 0 and 1.
            if (!std::isfinite(config.buy_prob) ||
                config.buy_prob < 0.0 ||
                config.buy_prob > 1.0) {
                return false;
            }

            // Calculate the minimum and maximum price changes.
            const Price min_delta =
                static_cast<Price>(config.min_offset) * TICK_SIZE;

            const Price max_delta =
                static_cast<Price>(config.max_offset) * TICK_SIZE;

            Price lowest_price{};
            Price highest_price{};

            if (!checked_add(config.reference_price,min_delta, lowest_price)) {
                return false;
            }

            if (!checked_add(config.reference_price, max_delta, highest_price)) {
                return false;
            }

            // Every generated price must be positive.
            if (lowest_price <= 0 || highest_price <= 0) {
                return false;
            }

            return true;
        }

    }


    OrderFlowGenerator::OrderFlowGenerator(const OrderFlowConfig& config)
        : config_(config),
          rng_(config.seed),
          next_Id_(config.starting_Id) {

        if (!is_valid_config(config_)) {
            throw std::invalid_argument(
                "Invalid OrderFlowGenerator configuration"
            );
        }
    }

    Order OrderFlowGenerator::generate_order(){
        if (id_exhausted){
            throw std::overflow_error("Order Id is exhausted.");
        }

        std::bernoulli_distribution buy_dist(config_.buy_prob);
        bool is_buy = buy_dist(rng_);

        std::uniform_int_distribution offset_dist(config_.min_offset, config_.max_offset);
        const auto offset_value = offset_dist(rng_);
        Price price = config_.reference_price + (static_cast<Price>(offset_value) * TICK_SIZE);

        std::uniform_int_distribution quantity_dist(config_.min_quantity, config_.max_quantity);
        Quantity quantity = quantity_dist(rng_); 

        Order order;
        order.orderid = next_Id_;
        order.price = price;
        order.quantity = quantity;
        order.side = is_buy? Side::Buy : Side::Sell ;

        if (next_Id_==std::numeric_limits<OrderId>::max()) id_exhausted = true;
        else ++next_Id_;

        return order;
    }

}