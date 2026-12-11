
#include "simulator/simulation_runner.hpp"

#include <gtest/gtest.h>
#include <cstddef>
#include <limits>
#include <stdexcept>

using namespace trading;
using namespace trading::simulator;

namespace {

    OrderFlowConfig make_config() {
        OrderFlowConfig config{};

        config.reference_price = 100;
        config.min_offset = -2;
        config.max_offset = 2;
        config.min_quantity = 1;
        config.max_quantity = 100;
        config.buy_prob = 0.5;
        config.starting_Id = 1001;
        config.seed = 42;

        return config;
    }

    OrderFlowConfig fixed_config(
        Side side,
        Price price = 100,
        Quantity quantity = 10,
        OrderId starting_id = 1001
    ) {
        OrderFlowConfig config = make_config();

        config.reference_price = price;
        config.min_offset = 0;
        config.max_offset = 0;
        config.min_quantity = quantity;
        config.max_quantity = quantity;
        config.buy_prob = (side == Side::Buy) ? 1.0 : 0.0;
        config.starting_Id = starting_id;

        return config;
    }

    Order make_order(
        OrderId id,
        Price price,
        Quantity quantity,
        Side side
    ) {
        Order order{};

        order.orderid = id;
        order.price = price;
        order.quantity = quantity;
        order.side = side;

        return order;
    }

}

// ============================================================
// 1. BASIC SIMULATION TESTS
// ============================================================

TEST(SimulationRunnerTests, ZeroOrdersReturnsZeroCounters) {

    Engine engine;
    OrderFlowGenerator generator(make_config());
    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(0);

    EXPECT_EQ(result.total_orders, 0);
    EXPECT_EQ(result.accepted_orders, 0);
    EXPECT_EQ(result.rejected_orders, 0);
    EXPECT_EQ(result.total_trades, 0);
}

TEST(SimulationRunnerTests, ProcessesSingleOrder) {

    Engine engine;
    OrderFlowGenerator generator(make_config());
    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.total_orders, 1);
    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.rejected_orders, 0);
    EXPECT_EQ(result.total_trades, 0);
}

TEST(SimulationRunnerTests, ProcessesThousandOrders) {

    Engine engine;
    OrderFlowGenerator generator(make_config());
    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1000);

    EXPECT_EQ(result.total_orders, 1000);
    EXPECT_EQ(result.accepted_orders, 1000);
    EXPECT_EQ(result.rejected_orders, 0);
}

TEST(SimulationRunnerTests, ProcessesLargeSimulation) {

    Engine engine;
    OrderFlowGenerator generator(make_config());
    SimulationRunner runner(generator, engine);

    constexpr std::size_t count = 10000;

    SimulationResult result = runner.run(count);

    EXPECT_EQ(result.total_orders, count);
    EXPECT_EQ(result.accepted_orders, count);
    EXPECT_EQ(result.rejected_orders, 0);
}

TEST(SimulationRunnerTests, MaintainsCounterInvariant) {

    Engine engine;
    OrderFlowGenerator generator(make_config());
    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1000);

    EXPECT_EQ(
        result.total_orders,
        result.accepted_orders + result.rejected_orders
    );
}

// ============================================================
// 2. NO MATCHING / SAME SIDE ORDERS
// ============================================================

TEST(SimulationRunnerTests, AllBuyOrdersProduceNoTrades) {

    Engine engine;

    OrderFlowGenerator generator(
        fixed_config(Side::Buy)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(100);

    EXPECT_EQ(result.total_orders, 100);
    EXPECT_EQ(result.accepted_orders, 100);
    EXPECT_EQ(result.rejected_orders, 0);
    EXPECT_EQ(result.total_trades, 0);
}

TEST(SimulationRunnerTests, AllSellOrdersProduceNoTrades) {

    Engine engine;

    OrderFlowGenerator generator(
        fixed_config(Side::Sell)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(100);

    EXPECT_EQ(result.total_orders, 100);
    EXPECT_EQ(result.accepted_orders, 100);
    EXPECT_EQ(result.rejected_orders, 0);
    EXPECT_EQ(result.total_trades, 0);
}

TEST(SimulationRunnerTests, NonCrossingPricesProduceNoTrades) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 110, 20, Side::Sell)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 100, 20)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.total_trades, 0);

    // Both orders should remain in the order book.
    EXPECT_TRUE(engine.cancel_order(101));
    EXPECT_TRUE(engine.cancel_order(1001));
}

// ============================================================
// 3. MATCHING AND TRADE COUNTING
// ============================================================

TEST(SimulationRunnerTests, GeneratedBuyMatchesManualSell) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 100, 10, Side::Sell)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 100, 10)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.total_orders, 1);
    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.rejected_orders, 0);
    EXPECT_EQ(result.total_trades, 1);

    // Both orders should be completely filled.
    EXPECT_FALSE(engine.cancel_order(101));
    EXPECT_FALSE(engine.cancel_order(1001));
}

TEST(SimulationRunnerTests, GeneratedSellMatchesManualBuy) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 100, 10, Side::Buy)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Sell, 100, 10)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.total_trades, 1);

    EXPECT_FALSE(engine.cancel_order(101));
    EXPECT_FALSE(engine.cancel_order(1001));
}

TEST(SimulationRunnerTests, CountsMultipleTradesFromSingleOrder) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 95, 10, Side::Sell)
        ).accepted
    );

    ASSERT_TRUE(
        engine.process_order(
            make_order(102, 100, 20, Side::Sell)
        ).accepted
    );

    ASSERT_TRUE(
        engine.process_order(
            make_order(103, 105, 30, Side::Sell)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 105, 60)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.total_orders, 1);
    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.rejected_orders, 0);
    EXPECT_EQ(result.total_trades, 3);

    EXPECT_FALSE(engine.cancel_order(101));
    EXPECT_FALSE(engine.cancel_order(102));
    EXPECT_FALSE(engine.cancel_order(103));
    EXPECT_FALSE(engine.cancel_order(1001));
}

TEST(SimulationRunnerTests, CountsTradesAtSamePriceLevel) {

    Engine engine;

    for (OrderId id = 101; id <= 103; ++id) {

        ASSERT_TRUE(
            engine.process_order(
                make_order(id, 100, 10, Side::Sell)
            ).accepted
        );
    }

    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 100, 30)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.total_trades, 3);

    EXPECT_FALSE(engine.cancel_order(101));
    EXPECT_FALSE(engine.cancel_order(102));
    EXPECT_FALSE(engine.cancel_order(103));
}

TEST(SimulationRunnerTests, HandlesPartiallyFilledRestingOrder) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 100, 50, Side::Sell)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 100, 20)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.total_trades, 1);

    // The generated buy must be completely filled.
    EXPECT_FALSE(engine.cancel_order(1001));

    // Exactly 30 units should remain in the resting sell.
    auto remaining = engine.process_order(
        make_order(201, 100, 30, Side::Buy)
    );

    ASSERT_TRUE(remaining.accepted);
    ASSERT_EQ(remaining.trades.size(), 1);
    EXPECT_EQ(remaining.trades.front().quantity, 30);
    EXPECT_EQ(remaining.remaining_quantity, 0);

    EXPECT_FALSE(engine.cancel_order(101));
}

TEST(SimulationRunnerTests, HandlesPartiallyFilledIncomingOrder) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 100, 20, Side::Sell)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 100, 50)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.accepted_orders, 1);
    EXPECT_EQ(result.total_trades, 1);

    EXPECT_FALSE(engine.cancel_order(101));

    // The generated buy should have 30 units remaining.
    auto remaining = engine.process_order(
        make_order(201, 100, 30, Side::Sell)
    );

    ASSERT_TRUE(remaining.accepted);
    ASSERT_EQ(remaining.trades.size(), 1);
    EXPECT_EQ(remaining.trades.front().quantity, 30);
    EXPECT_EQ(remaining.remaining_quantity, 0);

    EXPECT_FALSE(engine.cancel_order(1001));
}

// ============================================================
// 4. REJECTION HANDLING
// ============================================================

TEST(SimulationRunnerTests, CountsDuplicateOrderIdRejection) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(1001, 100, 10, Side::Buy)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.total_orders, 1);
    EXPECT_EQ(result.accepted_orders, 0);
    EXPECT_EQ(result.rejected_orders, 1);
    EXPECT_EQ(result.total_trades, 0);
}

TEST(SimulationRunnerTests, ContinuesAfterRejectedOrder) {

    Engine engine;

    // The second generated order will have a duplicate ID.
    ASSERT_TRUE(
        engine.process_order(
            make_order(1002, 100, 10, Side::Buy)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(3);

    EXPECT_EQ(result.total_orders, 3);
    EXPECT_EQ(result.accepted_orders, 2);
    EXPECT_EQ(result.rejected_orders, 1);
    EXPECT_EQ(result.total_trades, 0);

    // Verify orders before and after the rejection exist.
    EXPECT_TRUE(engine.cancel_order(1001));
    EXPECT_TRUE(engine.cancel_order(1003));

    // The original duplicate order must remain.
    EXPECT_TRUE(engine.cancel_order(1002));
}

TEST(SimulationRunnerTests, HandlesAllOrdersBeingRejected) {

    Engine engine;

    for (OrderId id = 1001; id <= 1005; ++id) {

        ASSERT_TRUE(
            engine.process_order(
                make_order(id, 100, 10, Side::Buy)
            ).accepted
        );
    }

    OrderFlowGenerator generator(
        fixed_config(Side::Buy)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(5);

    EXPECT_EQ(result.total_orders, 5);
    EXPECT_EQ(result.accepted_orders, 0);
    EXPECT_EQ(result.rejected_orders, 5);
    EXPECT_EQ(result.total_trades, 0);

    // Original orders must remain unaffected.
    for (OrderId id = 1001; id <= 1005; ++id) {
        EXPECT_TRUE(engine.cancel_order(id));
    }
}

TEST(SimulationRunnerTests, RejectedOrderDoesNotExecuteTrades) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(1001, 90, 10, Side::Buy)
        ).accepted
    );

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 100, 10, Side::Sell)
        ).accepted
    );

    // This generated buy could match order 101,
    // but its duplicate ID must cause rejection.
    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 105, 10, 1001)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.total_orders, 1);
    EXPECT_EQ(result.accepted_orders, 0);
    EXPECT_EQ(result.rejected_orders, 1);
    EXPECT_EQ(result.total_trades, 0);

    EXPECT_TRUE(engine.cancel_order(1001));
    EXPECT_TRUE(engine.cancel_order(101));
}

// ============================================================
// 5. STATE PERSISTENCE AND REPEATED RUNS
// ============================================================

TEST(SimulationRunnerTests, CountersResetBetweenRuns) {

    Engine engine;
    OrderFlowGenerator generator(make_config());
    SimulationRunner runner(generator, engine);

    SimulationResult first = runner.run(100);
    SimulationResult second = runner.run(50);

    EXPECT_EQ(first.total_orders, 100);
    EXPECT_EQ(second.total_orders, 50);

    EXPECT_EQ(first.accepted_orders, 100);
    EXPECT_EQ(second.accepted_orders, 50);

    EXPECT_EQ(first.rejected_orders, 0);
    EXPECT_EQ(second.rejected_orders, 0);
}

TEST(SimulationRunnerTests, GeneratorStatePersistsBetweenRuns) {

    Engine engine;

    OrderFlowGenerator generator(
        fixed_config(Side::Buy)
    );

    SimulationRunner runner(generator, engine);

    runner.run(3);
    runner.run(2);

    // All five IDs must have been generated sequentially.
    for (OrderId id = 1001; id <= 1005; ++id) {
        EXPECT_TRUE(engine.cancel_order(id));
    }

    // The next ID should be 1006.
    Order next = generator.generate_order();

    EXPECT_EQ(next.orderid, 1006);
}

TEST(SimulationRunnerTests, EngineStatePersistsBetweenRuns) {

    Engine engine;

    OrderFlowGenerator generator(
        fixed_config(Side::Buy)
    );

    SimulationRunner runner(generator, engine);

    runner.run(10);
    runner.run(5);

    // Orders from both runs must exist in the same Engine.
    for (OrderId id = 1001; id <= 1015; ++id) {
        EXPECT_TRUE(engine.cancel_order(id));
    }
}

TEST(SimulationRunnerTests, ZeroOrderRunDoesNotAdvanceGenerator) {

    Engine engine;

    OrderFlowGenerator generator(
        fixed_config(Side::Buy)
    );

    SimulationRunner runner(generator, engine);

    runner.run(0);
    runner.run(0);

    Order order = generator.generate_order();

    EXPECT_EQ(order.orderid, 1001);
}

TEST(SimulationRunnerTests, TradeCountersResetBetweenRuns) {

    Engine engine;

    ASSERT_TRUE(
        engine.process_order(
            make_order(101, 100, 10, Side::Sell)
        ).accepted
    );

    OrderFlowGenerator generator(
        fixed_config(Side::Buy, 100, 10)
    );

    SimulationRunner runner(generator, engine);

    SimulationResult first = runner.run(1);
    SimulationResult second = runner.run(1);

    EXPECT_EQ(first.total_trades, 1);
    EXPECT_EQ(second.total_trades, 0);

    EXPECT_EQ(first.total_orders, 1);
    EXPECT_EQ(second.total_orders, 1);

    // A zero-order run must also return fresh counters.
    SimulationResult empty = runner.run(0);

    EXPECT_EQ(empty.total_orders, 0);
    EXPECT_EQ(empty.accepted_orders, 0);
    EXPECT_EQ(empty.rejected_orders, 0);
    EXPECT_EQ(empty.total_trades, 0);
}

// ============================================================
// 6. ORDER ID OVERFLOW AND EXCEPTION PROPAGATION
// ============================================================

TEST(SimulationRunnerTests, PropagatesOrderIdExhaustion) {

    Engine engine;

    OrderFlowConfig config = fixed_config(Side::Buy);

    config.starting_Id =
        std::numeric_limits<OrderId>::max();

    OrderFlowGenerator generator(config);
    SimulationRunner runner(generator, engine);

    SimulationResult result = runner.run(1);

    EXPECT_EQ(result.total_orders, 1);
    EXPECT_EQ(result.accepted_orders, 1);

    // All available IDs have now been exhausted.
    EXPECT_THROW(
        runner.run(1),
        std::overflow_error
    );

    // Zero orders should not call the exhausted generator.
    EXPECT_NO_THROW(runner.run(0));

    // The previously submitted order must still exist.
    EXPECT_TRUE(
        engine.cancel_order(
            std::numeric_limits<OrderId>::max()
        )
    );
}

TEST(SimulationRunnerTests, HandlesExhaustionDuringSimulation) {

    Engine engine;

    const OrderId max_id =
        std::numeric_limits<OrderId>::max();

    OrderFlowConfig config = fixed_config(Side::Buy);

    config.starting_Id = max_id - 1;

    OrderFlowGenerator generator(config);
    SimulationRunner runner(generator, engine);

    // Only two valid IDs remain, but we request three orders.
    EXPECT_THROW(
        runner.run(3),
        std::overflow_error
    );

    // Orders processed before the exception must remain.
    EXPECT_TRUE(engine.cancel_order(max_id - 1));
    EXPECT_TRUE(engine.cancel_order(max_id));

    // The generator must remain exhausted.
    EXPECT_THROW(
        runner.run(1),
        std::overflow_error
    );
}

// ============================================================
// 7. DETERMINISTIC SIMULATION
// ============================================================

TEST(SimulationRunnerTests, SameSeedProducesSameSimulationResults) {

    Engine engine1;
    Engine engine2;

    OrderFlowConfig config1 = make_config();
    OrderFlowConfig config2 = make_config();

    config1.seed = 12345;
    config2.seed = 12345;

    OrderFlowGenerator generator1(config1);
    OrderFlowGenerator generator2(config2);

    SimulationRunner runner1(generator1, engine1);
    SimulationRunner runner2(generator2, engine2);

    SimulationResult first = runner1.run(1000);
    SimulationResult second = runner2.run(1000);

    EXPECT_EQ(first.total_orders, second.total_orders);
    EXPECT_EQ(first.accepted_orders, second.accepted_orders);
    EXPECT_EQ(first.rejected_orders, second.rejected_orders);
    EXPECT_EQ(first.total_trades, second.total_trades);

    // Verify both Engines contain the same active order IDs.
    for (OrderId id = 1001; id < 2001; ++id) {

        EXPECT_EQ(
            engine1.cancel_order(id),
            engine2.cancel_order(id)
        );
    }
}
