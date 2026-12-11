
#include "simulator/order_flow_generator.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

using namespace trading;
using namespace trading::simulator;

namespace {

    OrderFlowConfig make_valid_config() {
        return OrderFlowConfig{};
    }

}

// ============================================================
// 1. CONSTRUCTOR TESTS
// ============================================================

TEST(OrderFlowGeneratorTests, AcceptsDefaultConfiguration) {

    OrderFlowConfig config;

    EXPECT_NO_THROW({
        OrderFlowGenerator generator(config);
    });
}

TEST(OrderFlowGeneratorTests, AcceptsValidCustomConfiguration) {

    OrderFlowConfig config;

    config.reference_price = 500;
    config.min_offset = -5;
    config.max_offset = 5;
    config.min_quantity = 10;
    config.max_quantity = 500;
    config.buy_prob = 0.7;
    config.starting_Id = 2000;
    config.seed = 12345;

    EXPECT_NO_THROW({
        OrderFlowGenerator generator(config);
    });
}

// ============================================================
// 2. REFERENCE PRICE VALIDATION
// ============================================================

TEST(OrderFlowGeneratorTests, RejectsZeroReferencePrice) {

    OrderFlowConfig config = make_valid_config();
    config.reference_price = 0;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsNegativeReferencePrice) {

    OrderFlowConfig config = make_valid_config();
    config.reference_price = -100;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsReferencePriceNotFollowingTickSize) {

    OrderFlowConfig config = make_valid_config();
    config.reference_price = 103;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

// ============================================================
// 3. PRICE OFFSET CONFIGURATION VALIDATION
// ============================================================

TEST(OrderFlowGeneratorTests, RejectsInvalidOffsetRange) {

    OrderFlowConfig config = make_valid_config();

    config.min_offset = 5;
    config.max_offset = -5;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsConfigurationProducingZeroPrice) {

    OrderFlowConfig config = make_valid_config();

    config.reference_price = 5;
    config.min_offset = -1;
    config.max_offset = 0;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsConfigurationProducingNegativePrice) {

    OrderFlowConfig config = make_valid_config();

    config.reference_price = 5;
    config.min_offset = -2;
    config.max_offset = 0;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsMaximumPriceOverflow) {

    OrderFlowConfig config = make_valid_config();

    constexpr Price max_aligned_price =
        std::numeric_limits<Price>::max()
        - (std::numeric_limits<Price>::max() % TICK_SIZE);

    config.reference_price = max_aligned_price;
    config.min_offset = 0;
    config.max_offset = 1;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

// ============================================================
// 4. QUANTITY CONFIGURATION VALIDATION
// ============================================================

TEST(OrderFlowGeneratorTests, RejectsZeroMinimumQuantity) {

    OrderFlowConfig config = make_valid_config();

    config.min_quantity = 0;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsInvalidQuantityRange) {

    OrderFlowConfig config = make_valid_config();

    config.min_quantity = 100;
    config.max_quantity = 10;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

// ============================================================
// 5. BUY PROBABILITY CONFIGURATION VALIDATION
// ============================================================

TEST(OrderFlowGeneratorTests, RejectsNegativeBuyProbability) {

    OrderFlowConfig config = make_valid_config();

    config.buy_prob = -0.1;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsBuyProbabilityGreaterThanOne) {

    OrderFlowConfig config = make_valid_config();

    config.buy_prob = 1.1;

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsNanBuyProbability) {

    OrderFlowConfig config = make_valid_config();

    config.buy_prob =
        std::numeric_limits<double>::quiet_NaN();

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

TEST(OrderFlowGeneratorTests, RejectsInfiniteBuyProbability) {

    OrderFlowConfig config = make_valid_config();

    config.buy_prob =
        std::numeric_limits<double>::infinity();

    EXPECT_THROW(
    {
        OrderFlowGenerator generator{config};
    },
    std::invalid_argument
);
}

// ============================================================
// 6. ORDER ID GENERATION TESTS
// ============================================================

TEST(OrderFlowGeneratorTests, GeneratesSequentialOrderIds) {

    OrderFlowConfig config = make_valid_config();

    config.starting_Id = 500;

    OrderFlowGenerator generator(config);

    Order first = generator.generate_order();
    Order second = generator.generate_order();
    Order third = generator.generate_order();

    EXPECT_EQ(first.orderid, 500);
    EXPECT_EQ(second.orderid, 501);
    EXPECT_EQ(third.orderid, 502);
}

TEST(OrderFlowGeneratorTests, GeneratesUniqueOrderIds) {

    OrderFlowGenerator generator(make_valid_config());

    for (OrderId i = 0; i < 1000; ++i) {

        Order order = generator.generate_order();

        EXPECT_EQ(order.orderid, 1001 + i);
    }
}

TEST(OrderFlowGeneratorTests, UsesConfiguredStartingOrderId) {

    OrderFlowConfig config = make_valid_config();

    config.starting_Id = 98765;

    OrderFlowGenerator generator(config);

    Order order = generator.generate_order();

    EXPECT_EQ(order.orderid, 98765);
}

TEST(OrderFlowGeneratorTests, SupportsMaximumOrderIdOnce) {

    OrderFlowConfig config = make_valid_config();

    config.starting_Id =
        std::numeric_limits<OrderId>::max();

    OrderFlowGenerator generator(config);

    Order order = generator.generate_order();

    EXPECT_EQ(
        order.orderid,
        std::numeric_limits<OrderId>::max()
    );
}

TEST(OrderFlowGeneratorTests, RejectsOrderIdAfterOverflow) {

    OrderFlowConfig config = make_valid_config();

    config.starting_Id =
        std::numeric_limits<OrderId>::max();

    OrderFlowGenerator generator(config);

    // First order uses the maximum ID.
    EXPECT_NO_THROW(generator.generate_order());

    // The next call must not wrap around to zero.
    EXPECT_THROW(
        generator.generate_order(),
        std::overflow_error
    );
}

// ============================================================
// 7. PRICE GENERATION TESTS
// ============================================================

TEST(OrderFlowGeneratorTests, GeneratesPricesWithinConfiguredRange) {

    OrderFlowConfig config = make_valid_config();

    config.reference_price = 100;
    config.min_offset = -2;
    config.max_offset = 2;

    OrderFlowGenerator generator(config);

    for (int i = 0; i < 1000; ++i) {

        Order order = generator.generate_order();

        EXPECT_GE(order.price, 90);
        EXPECT_LE(order.price, 110);
    }
}

TEST(OrderFlowGeneratorTests, GeneratedPricesFollowTickSize) {

    OrderFlowGenerator generator(make_valid_config());

    for (int i = 0; i < 1000; ++i) {

        Order order = generator.generate_order();

        EXPECT_EQ(order.price % TICK_SIZE, 0);
    }
}

TEST(OrderFlowGeneratorTests, GeneratesExactPriceWithFixedOffset) {

    OrderFlowConfig config = make_valid_config();

    config.reference_price = 100;
    config.min_offset = 2;
    config.max_offset = 2;

    OrderFlowGenerator generator(config);

    Order order = generator.generate_order();

    EXPECT_EQ(order.price, 110);
}

TEST(OrderFlowGeneratorTests, GeneratesLowestPriceWithFixedOffset) {

    OrderFlowConfig config = make_valid_config();

    config.reference_price = 100;
    config.min_offset = -2;
    config.max_offset = -2;

    OrderFlowGenerator generator(config);

    Order order = generator.generate_order();

    EXPECT_EQ(order.price, 90);
}

TEST(OrderFlowGeneratorTests, GeneratesReferencePriceWithZeroOffset) {

    OrderFlowConfig config = make_valid_config();

    config.reference_price = 250;
    config.min_offset = 0;
    config.max_offset = 0;

    OrderFlowGenerator generator(config);

    Order order = generator.generate_order();

    EXPECT_EQ(order.price, 250);
}

// ============================================================
// 8. QUANTITY GENERATION TESTS
// ============================================================

TEST(OrderFlowGeneratorTests, GeneratesQuantityWithinConfiguredRange) {

    OrderFlowConfig config = make_valid_config();

    config.min_quantity = 10;
    config.max_quantity = 100;

    OrderFlowGenerator generator(config);

    for (int i = 0; i < 1000; ++i) {

        Order order = generator.generate_order();

        EXPECT_GE(order.quantity, 10);
        EXPECT_LE(order.quantity, 100);
    }
}

TEST(OrderFlowGeneratorTests, GeneratesExactQuantityWithFixedRange) {

    OrderFlowConfig config = make_valid_config();

    config.min_quantity = 50;
    config.max_quantity = 50;

    OrderFlowGenerator generator(config);

    for (int i = 0; i < 100; ++i) {

        Order order = generator.generate_order();

        EXPECT_EQ(order.quantity, 50);
    }
}

TEST(OrderFlowGeneratorTests, SupportsLargeQuantities) {

    OrderFlowConfig config = make_valid_config();

    config.min_quantity = std::numeric_limits<Quantity>::max() - 10;
    config.max_quantity = std::numeric_limits<Quantity>::max();

    OrderFlowGenerator generator(config);

    for (int i = 0; i < 100; ++i) {

        Order order = generator.generate_order();

        EXPECT_GE(
            order.quantity,
            std::numeric_limits<Quantity>::max() - 10
        );

        EXPECT_LE(
            order.quantity,
            std::numeric_limits<Quantity>::max()
        );
    }
}

// ============================================================
// 9. BUY / SELL GENERATION TESTS
// ============================================================

TEST(OrderFlowGeneratorTests, ProbabilityOneAlwaysGeneratesBuy) {

    OrderFlowConfig config = make_valid_config();

    config.buy_prob = 1.0;

    OrderFlowGenerator generator(config);

    for (int i = 0; i < 1000; ++i) {

        Order order = generator.generate_order();

        EXPECT_EQ(order.side, Side::Buy);
    }
}

TEST(OrderFlowGeneratorTests, ProbabilityZeroAlwaysGeneratesSell) {

    OrderFlowConfig config = make_valid_config();

    config.buy_prob = 0.0;

    OrderFlowGenerator generator(config);

    for (int i = 0; i < 1000; ++i) {

        Order order = generator.generate_order();

        EXPECT_EQ(order.side, Side::Sell);
    }
}

// ============================================================
// 10. STATISTICAL PROBABILITY TEST
// ============================================================

TEST(OrderFlowGeneratorTests, ApproximatelyFollowsBuyProbability) {

    OrderFlowConfig config = make_valid_config();

    config.buy_prob = 0.7;
    config.seed = 12345;

    OrderFlowGenerator generator(config);

    constexpr int total_orders = 20000;

    int buy_count = 0;

    for (int i = 0; i < total_orders; ++i) {

        Order order = generator.generate_order();

        if (order.side == Side::Buy) {
            ++buy_count;
        }
    }

    double actual_probability =
        static_cast<double>(buy_count) / total_orders;

    // Allow a 3 percentage point statistical tolerance.
    EXPECT_NEAR(actual_probability, 0.7, 0.03);
}

// ============================================================
// 11. RANDOM SEED / DETERMINISM TESTS
// ============================================================

TEST(OrderFlowGeneratorTests, SameSeedProducesSameSequence) {

    OrderFlowConfig config1 = make_valid_config();
    OrderFlowConfig config2 = make_valid_config();

    config1.seed = 123456;
    config2.seed = 123456;

    OrderFlowGenerator generator1(config1);
    OrderFlowGenerator generator2(config2);

    for (int i = 0; i < 1000; ++i) {

        Order first = generator1.generate_order();
        Order second = generator2.generate_order();

        EXPECT_EQ(first.orderid, second.orderid);
        EXPECT_EQ(first.price, second.price);
        EXPECT_EQ(first.quantity, second.quantity);
        EXPECT_EQ(first.side, second.side);
    }
}

TEST(OrderFlowGeneratorTests, SeedDoesNotChangeStartingOrderId) {

    OrderFlowConfig config = make_valid_config();

    config.seed = 987654;
    config.starting_Id = 5000;

    OrderFlowGenerator generator(config);

    Order order = generator.generate_order();

    EXPECT_EQ(order.orderid, 5000);
}

// ============================================================
// 12. COMPLETE ORDER VALIDITY TEST
// ============================================================

TEST(OrderFlowGeneratorTests, GeneratesStructurallyValidOrders) {

    OrderFlowGenerator generator(make_valid_config());

    for (int i = 0; i < 1000; ++i) {

        Order order = generator.generate_order();

        EXPECT_GT(order.orderid, 0);
        EXPECT_GT(order.price, 0);
        EXPECT_GT(order.quantity, 0);

        EXPECT_EQ(order.price % TICK_SIZE, 0);

        EXPECT_TRUE(
            order.side == Side::Buy ||
            order.side == Side::Sell
        );
    }
}

// ============================================================
// 13. GENERATOR STATE TEST
// ============================================================

TEST(OrderFlowGeneratorTests, GeneratingOrdersDoesNotResetIdSequence) {

    OrderFlowGenerator generator(make_valid_config());

    Order first = generator.generate_order();

    for (int i = 0; i < 50; ++i) {
        generator.generate_order();
    }

    Order last = generator.generate_order();

    EXPECT_EQ(first.orderid, 1001);
    EXPECT_EQ(last.orderid, 1052);
}
