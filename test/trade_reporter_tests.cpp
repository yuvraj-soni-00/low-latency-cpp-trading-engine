#include <gtest/gtest.h>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "trade_reporter.hpp"
#include "command_parser.hpp"
#include "matching_engine.hpp"
#include "order_flow_generator.hpp"
#include "simulation_runner.hpp"

using namespace trading;
using namespace trading::simulator;

namespace {
trade make_trade(OrderId buy, OrderId sell, Price price, Quantity qty) {
    trade t{};
    t.buy_order_Id = buy;
    t.ask_order_Id = sell;
    t.price = price;
    t.quantity = qty;
    return t;
}

Order make_order(OrderId id, Side side, Price price, Quantity qty) {
    Order o{};
    o.orderid = id;
    o.side = side;
    o.price = price;
    o.quantity = qty;
    return o;
}

std::string summary(std::size_t total, std::size_t accepted,
                    std::size_t rejected, std::size_t trades) {
    return "Simulation completed.\nTotal orders: " + std::to_string(total)
        + "\nAccepted orders: " + std::to_string(accepted)
        + "\nRejected orders: " + std::to_string(rejected)
        + "\nTotal trades: " + std::to_string(trades) + "\n";
}
void expect_summary_output(
    const std::string& actual,
    const std::string& expected
) {
    ASSERT_TRUE(actual.size() >= expected.size()
                && actual.compare(0, expected.size(), expected) == 0)
        << "Expected prefix:\n" << expected
        << "\nActual output:\n" << actual;

    EXPECT_EQ(
        actual.find("TRADE |", expected.size()),
        std::string::npos
    );
}

void expect_same_trade(const trade& a, const trade& b) {
    EXPECT_EQ(a.buy_order_Id, b.buy_order_Id);
    EXPECT_EQ(a.ask_order_Id, b.ask_order_Id);
    EXPECT_EQ(a.price, b.price);
    EXPECT_EQ(a.quantity, b.quantity);
}
} // namespace

// 4.4.5.1: TradeReporter unit tests
class TradeReporterTest : public ::testing::Test {
protected:
    std::ostringstream output;
    TradeReporter reporter{output};
    const trade t1 = make_trade(1001, 1002, 100, 50);
    const trade t2 = make_trade(1003, 1004, 105, 25);
    const trade t3 = make_trade(1005, 1006, 110, 75);
    const std::vector<trade> history{t1, t2, t3};
    const std::string line1 = "TRADE | BUY=1001 | SELL=1002 | PRICE=100 | QTY=50\n";
    const std::string line2 = "TRADE | BUY=1003 | SELL=1004 | PRICE=105 | QTY=25\n";
    const std::string line3 = "TRADE | BUY=1005 | SELL=1006 | PRICE=110 | QTY=75\n";
};

TEST_F(TradeReporterTest, SingleTradeFormatting) {
    reporter.report_trade(t1);
    EXPECT_EQ(output.str(), line1);
}
TEST_F(TradeReporterTest, MultipleTradeReportsAppendOutput) {
    reporter.report_trade(t1);
    reporter.report_trade(t2);
    reporter.report_trade(t3);
    EXPECT_EQ(output.str(), line1 + line2 + line3);
}
TEST_F(TradeReporterTest, Large64BitValues) {
    reporter.report_trade(make_trade(std::numeric_limits<OrderId>::max(),
        std::numeric_limits<OrderId>::max() - 1,
        std::numeric_limits<Price>::max(), std::numeric_limits<Quantity>::max()));
    EXPECT_EQ(output.str(), "TRADE | BUY=18446744073709551615 | "
        "SELL=18446744073709551614 | PRICE=9223372036854775807 | "
        "QTY=18446744073709551615\n");
}
TEST_F(TradeReporterTest, IndependentOutputStreams) {
    std::ostringstream second;
    TradeReporter other{second};
    reporter.report_trade(t1);
    other.report_trade(t2);
    EXPECT_EQ(output.str(), line1);
    EXPECT_EQ(second.str(), line2);
}
TEST_F(TradeReporterTest, RejectedOrder) {
    Orderprocessingresult r{};
    r.accepted = false;
    reporter.report_order_result(r);
    EXPECT_EQ(output.str(), "Order rejected by Engine.\n");
}
TEST_F(TradeReporterTest, AcceptedOrderWithoutTrades) {
    Orderprocessingresult r{};
    r.accepted = true;
    r.remaining_quantity = 100;
    reporter.report_order_result(r);
    EXPECT_EQ(output.str(), "Order accepted.\nTrades executed: 0\nRemaining quantity: 100\n");
}
TEST_F(TradeReporterTest, FullyFilledOrder) {
    Orderprocessingresult r{};
    r.accepted = true;
    r.remaining_quantity = 0;
    r.trades = {t1};
    reporter.report_order_result(r);
    EXPECT_EQ(output.str(), "Order accepted.\nTrades executed: 1\n" + line1 + "Remaining quantity: 0\n");
}
TEST_F(TradeReporterTest, PartiallyFilledOrder) {
    Orderprocessingresult r{};
    r.accepted = true;
    r.remaining_quantity = 30;
    r.trades = {t1};
    reporter.report_order_result(r);
    EXPECT_EQ(output.str(), "Order accepted.\nTrades executed: 1\n" + line1 + "Remaining quantity: 30\n");
}
TEST_F(TradeReporterTest, OrderWithMultipleTrades) {
    Orderprocessingresult r{};
    r.accepted = true;
    r.remaining_quantity = 20;
    r.trades = {t1, t2, t3};
    reporter.report_order_result(r);
    EXPECT_EQ(output.str(), "Order accepted.\nTrades executed: 3\n" + line1 + line2 + line3 + "Remaining quantity: 20\n");
}
TEST_F(TradeReporterTest, NormalSimulationSummary) {
    SimulationResult r{};
    r.total_orders = 1000; r.accepted_orders = 950;
    r.rejected_orders = 50; r.total_trades = 627;
    reporter.report_simulation_result(r);
    expect_summary_output(output.str(), summary(1000, 950, 50, 627));
}
TEST_F(TradeReporterTest, ZeroOrderSimulation) {
    reporter.report_simulation_result(SimulationResult{});
    expect_summary_output(output.str(), summary(0, 0, 0, 0));
}
TEST_F(TradeReporterTest, AllOrdersRejected) {
    SimulationResult r{};
    r.total_orders = 100; r.rejected_orders = 100;
    reporter.report_simulation_result(r);
    expect_summary_output(output.str(), summary(100, 0, 100, 0));
}
TEST_F(TradeReporterTest, MoreTradesThanOrders) {
    SimulationResult r{};
    r.total_orders = 10; r.accepted_orders = 10; r.total_trades = 25;
    reporter.report_simulation_result(r);
    expect_summary_output(output.str(), summary(10, 10, 0, 25));
}
TEST_F(TradeReporterTest, ReportEntireHistory) {
    reporter.report_trade_range(history, 0, 3);
    EXPECT_EQ(output.str(), line1 + line2 + line3);
}
TEST_F(TradeReporterTest, ReportPartialHistory) {
    reporter.report_trade_range(history, 1, 3);
    EXPECT_EQ(output.str(), line2 + line3);
}
TEST_F(TradeReporterTest, ReportSingleTradeFromHistory) {
    reporter.report_trade_range(history, 1, 2);
    EXPECT_EQ(output.str(), line2);
}
TEST_F(TradeReporterTest, EndIndexIsExclusive) {
    reporter.report_trade_range(history, 0, 2);
    EXPECT_EQ(output.str(), line1 + line2);
}
TEST_F(TradeReporterTest, EmptyRangeAtBeginning) {
    reporter.report_trade_range(history, 0, 0);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, EmptyRangeInMiddle) {
    reporter.report_trade_range(history, 1, 1);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, EmptyRangeAtEnd) {
    reporter.report_trade_range(history, 3, 3);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, EmptyHistory) {
    const std::vector<trade> empty;
    reporter.report_trade_range(empty, 0, 0);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, ReversedRangeThrows) {
    EXPECT_THROW(reporter.report_trade_range(history, 2, 1), std::invalid_argument);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, EndIndexOutOfBoundsThrows) {
    EXPECT_THROW(reporter.report_trade_range(history, 0, 4), std::out_of_range);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, BothIndicesOutOfBoundsThrow) {
    EXPECT_THROW(reporter.report_trade_range(history, 4, 5), std::out_of_range);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, EmptyRangeOutsideHistoryThrows) {
    EXPECT_THROW(reporter.report_trade_range(history, 4, 4), std::out_of_range);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, NonEmptyRangeOnEmptyHistoryThrows) {
    const std::vector<trade> empty;
    EXPECT_THROW(reporter.report_trade_range(empty, 0, 1), std::out_of_range);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, MaximumEndIndexThrows) {
    EXPECT_THROW(reporter.report_trade_range(history, 0,
        std::numeric_limits<std::size_t>::max()), std::out_of_range);
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, InvalidRangePreservesExistingOutput) {
    reporter.report_trade(t1);
    EXPECT_THROW(reporter.report_trade_range(history, 0, 4), std::out_of_range);
    EXPECT_EQ(output.str(), line1);
}
TEST_F(TradeReporterTest, ReportsOnlyNewlyAppendedTrades) {
    std::vector<trade> h{t1};
    const auto start = h.size();
    h.push_back(t2); h.push_back(t3);
    reporter.report_trade_range(h, start, h.size());
    EXPECT_EQ(output.str(), line2 + line3);
}
TEST_F(TradeReporterTest, NoNewTradesProduceNoOutput) {
    reporter.report_trade_range(history, history.size(), history.size());
    EXPECT_TRUE(output.str().empty());
}
TEST_F(TradeReporterTest, ReportingDoesNotModifyHistory) {
    auto h = history;
    reporter.report_trade_range(h, 0, h.size());
    ASSERT_EQ(h.size(), history.size());
    for (std::size_t i = 0; i < h.size(); ++i) expect_same_trade(h[i], history[i]);
}
TEST_F(TradeReporterTest, SummaryContainsNoIndividualTrades) {
    SimulationResult r{};
    r.total_orders = 100; r.accepted_orders = 100; r.total_trades = 50;
    reporter.report_simulation_result(r);
    EXPECT_EQ(output.str().find("TRADE |"), std::string::npos);
}
TEST_F(TradeReporterTest, VerboseOutputFollowedBySummary) {
    SimulationResult r{};
    r.total_orders = 5; r.accepted_orders = 5; r.total_trades = 2;
    reporter.report_trade_range(history, 1, 3);
    reporter.report_simulation_result(r);
    expect_summary_output(
        output.str(),
        line2 + line3 + summary(5, 5, 0, 2)
    );
}
TEST_F(TradeReporterTest, RepeatedRangesDoNotRetainInternalState) {
    reporter.report_trade_range(history, 0, 1);
    reporter.report_trade_range(history, 1, 2);
    reporter.report_trade_range(history, 2, 3);
    EXPECT_EQ(output.str(), line1 + line2 + line3);
}

// 4.4.5.2: Command parser unit tests (additional coverage)
namespace {
void expect_simulate(const std::string& text, std::size_t count, ReportingMode mode) {
    SCOPED_TRACE(text);
    const auto r = parse_command(text);
    ASSERT_TRUE(r.success) << r.error;
    EXPECT_EQ(r.command.commandtype, Commandtype::Simulate);
    EXPECT_EQ(r.command.order_count, count);
    EXPECT_EQ(r.command.reporting, mode);
}
void expect_rejected(const std::string& text) {
    SCOPED_TRACE(text);
    const auto r = parse_command(text);
    EXPECT_FALSE(r.success);
    EXPECT_FALSE(r.error.empty());
}
} // namespace

TEST(ReportingParserTest, DefaultSummary) {
    expect_simulate("SIMULATE 1000", 1000, ReportingMode::Summary);
}
TEST(ReportingParserTest, ExplicitSummary) {
    expect_simulate("SIMULATE 1000 SUMMARY", 1000, ReportingMode::Summary);
}
TEST(ReportingParserTest, ExplicitVerbose) {
    expect_simulate("SIMULATE 1000 VERBOSE", 1000, ReportingMode::Verbose);
}
TEST(ReportingParserTest, CaseInsensitiveModes) {
    expect_simulate("simulate 1000 verbose", 1000, ReportingMode::Verbose);
    expect_simulate("SiMuLaTe 1000 VeRbOsE", 1000, ReportingMode::Verbose);
    expect_simulate("simulate 1000 SuMmArY", 1000, ReportingMode::Summary);
}
TEST(ReportingParserTest, Whitespace) {
    expect_simulate(" \tSIMULATE\t1000   ", 1000, ReportingMode::Summary);
    expect_simulate(" \tSIMULATE 1000\tVERBOSE  ", 1000, ReportingMode::Verbose);
}
TEST(ReportingParserTest, UnknownModesRejected) {
    for (const auto* text : {"SIMULATE 1000 RANDOM", "SIMULATE 1000 123", "SIMULATE 1000 VERB"})
        expect_rejected(text);
}
TEST(ReportingParserTest, ExtraArgumentsRejected) {
    expect_rejected("SIMULATE 1000 SUMMARY EXTRA");
    expect_rejected("SIMULATE 1000 VERBOSE SUMMARY");
}
TEST(ReportingParserTest, MissingCountRejected) {
    expect_rejected("SIMULATE");
    expect_rejected("SIMULATE VERBOSE");
}
TEST(ReportingParserTest, InvalidCountRejected) {
    for (const auto* text : {"SIMULATE -1", "SIMULATE 1.5", "SIMULATE 100x", "SIMULATE abc VERBOSE"})
        expect_rejected(text);
}
TEST(ReportingParserTest, ZeroCountAllowed) {
    expect_simulate("SIMULATE 0 VERBOSE", 0, ReportingMode::Verbose);
}
TEST(ReportingParserTest, CountBoundaryAndOverflow) {
    const auto max = std::numeric_limits<std::size_t>::max();
    const auto text = std::to_string(max);
    expect_simulate("SIMULATE " + text + " SUMMARY", max, ReportingMode::Summary);
    expect_rejected("SIMULATE " + text + "0 VERBOSE");
}
TEST(ReportingParserTest, NoModeLeaksBetweenCommands) {
    expect_simulate("SIMULATE 1 VERBOSE", 1, ReportingMode::Verbose);
    expect_simulate("SIMULATE 1", 1, ReportingMode::Summary);
    expect_simulate("SIMULATE 1 SUMMARY", 1, ReportingMode::Summary);
}

// 4.4.5.3: Component integration (not a replacement for the real CLI test)
namespace {
OrderFlowConfig fixed_config() {
    OrderFlowConfig c{};
    c.reference_price = 100;
    c.min_offset = 0; c.max_offset = 0;
    c.min_quantity = 10; c.max_quantity = 10;
    c.buy_prob = 1.0;
    c.starting_Id = 1001;
    c.seed = 42;
    return c;
}
struct ReportingSession {
    Engine engine;
    OrderFlowGenerator generator{fixed_config()};
    SimulationRunner runner{generator, engine};
    std::ostringstream output;
    TradeReporter reporter{output};
};
void seed_book(ReportingSession& s) {
    // 30 resting sell units, of which 5 are executed before simulation.
    ASSERT_TRUE(s.engine.process_order(make_order(1, Side::Sell, 100, 30)).accepted);
    const auto prior = s.engine.process_order(make_order(2, Side::Buy, 100, 5));
    ASSERT_TRUE(prior.accepted);
    ASSERT_EQ(prior.trades.size(), 1u);
    ASSERT_EQ(s.engine.trading_history().size(), 1u);
}
const std::string first_new = "TRADE | BUY=1001 | SELL=1 | PRICE=100 | QTY=10\n";
const std::string second_new = "TRADE | BUY=1002 | SELL=1 | PRICE=100 | QTY=10\n";
} // namespace

TEST(ReportingIntegrationTest, SummaryDoesNotPrintTrades) {
    ReportingSession s;
    ASSERT_NO_FATAL_FAILURE(seed_book(s));
    const auto command = parse_command("SIMULATE 2 SUMMARY");
    ASSERT_TRUE(command.success);
    ASSERT_EQ(command.command.reporting, ReportingMode::Summary);
    const auto r = s.runner.run(command.command.order_count);
    ASSERT_EQ(r.total_trades, 2u);
    s.reporter.report_simulation_result(r);
    expect_summary_output(s.output.str(), summary(2, 2, 0, 2));
    EXPECT_EQ(s.engine.trading_history().size(), 3u);
}
TEST(ReportingIntegrationTest, VerboseExcludesEarlierTrades) {
    ReportingSession s;
    ASSERT_NO_FATAL_FAILURE(seed_book(s));
    const auto command = parse_command("SIMULATE 2 VERBOSE");
    ASSERT_TRUE(command.success);
    ASSERT_EQ(command.command.reporting, ReportingMode::Verbose);
    const auto start = s.engine.trading_history().size();
    const auto r = s.runner.run(command.command.order_count);
    ASSERT_EQ(r.total_trades, 2u);
    const auto& h = s.engine.trading_history();
    ASSERT_EQ(h.size() - start, r.total_trades);
    s.reporter.report_trade_range(h, start, h.size());
    s.reporter.report_simulation_result(r);
    expect_summary_output(
        s.output.str(),
        first_new + second_new + summary(2, 2, 0, 2)
    );
}
TEST(ReportingIntegrationTest, ConsecutiveRunsDoNotRepeatTrades) {
    ReportingSession s;
    ASSERT_NO_FATAL_FAILURE(seed_book(s));
    auto start = s.engine.trading_history().size();
    const auto r1 = s.runner.run(1);
    ASSERT_EQ(r1.total_trades, 1u);
    s.reporter.report_trade_range(s.engine.trading_history(), start, s.engine.trading_history().size());
    start = s.engine.trading_history().size();
    const auto r2 = s.runner.run(1);
    ASSERT_EQ(r2.total_trades, 1u);
    s.reporter.report_trade_range(s.engine.trading_history(), start, s.engine.trading_history().size());
    EXPECT_EQ(s.output.str(), first_new + second_new);
}
TEST(ReportingIntegrationTest, ZeroOrderRunDoesNotReplayHistory) {
    ReportingSession s;
    ASSERT_NO_FATAL_FAILURE(seed_book(s));
    const auto start = s.engine.trading_history().size();
    const auto r = s.runner.run(0);
    s.reporter.report_trade_range(s.engine.trading_history(), start, s.engine.trading_history().size());
    s.reporter.report_simulation_result(r);
    expect_summary_output(s.output.str(), summary(0, 0, 0, 0));
    EXPECT_EQ(s.engine.trading_history().size(), start);
}
TEST(ReportingIntegrationTest, ReportingModesPreserveMatchingState) {
    ReportingSession a, b;
    ASSERT_NO_FATAL_FAILURE(seed_book(a));
    ASSERT_NO_FATAL_FAILURE(seed_book(b));
    const auto start = b.engine.trading_history().size();
    const auto ra = a.runner.run(2);
    const auto rb = b.runner.run(2);
    a.reporter.report_simulation_result(ra);
    b.reporter.report_trade_range(b.engine.trading_history(), start, b.engine.trading_history().size());
    b.reporter.report_simulation_result(rb);
    EXPECT_EQ(ra.total_orders, rb.total_orders);
    EXPECT_EQ(ra.accepted_orders, rb.accepted_orders);
    EXPECT_EQ(ra.rejected_orders, rb.rejected_orders);
    EXPECT_EQ(ra.total_trades, rb.total_trades);
    const auto& ha = a.engine.trading_history();
    const auto& hb = b.engine.trading_history();
    ASSERT_EQ(ha.size(), hb.size());
    for (std::size_t i = 0; i < ha.size(); ++i) expect_same_trade(ha[i], hb[i]);
    const auto follow_up = make_order(3, Side::Buy, 100, 10);
    const auto fa = a.engine.process_order(follow_up);
    const auto fb = b.engine.process_order(follow_up);
    ASSERT_TRUE(fa.accepted);
    ASSERT_TRUE(fb.accepted);
    EXPECT_EQ(fa.remaining_quantity, 5u);
    EXPECT_EQ(fa.remaining_quantity, fb.remaining_quantity);
    ASSERT_EQ(fa.trades.size(), 1u);
    ASSERT_EQ(fb.trades.size(), 1u);
    expect_same_trade(fa.trades.front(), fb.trades.front());
    EXPECT_EQ(fa.trades.front().quantity, 5u);
}
