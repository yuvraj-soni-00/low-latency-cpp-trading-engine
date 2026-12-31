// Phase 4.8 consolidated regression suite.
// 143 GoogleTest cases, plus 3 embedded CTest CLI scripts.
// The CMake registration extracts the CLI scripts into the build directory.
// Keep original Phase 0-3 tests and existing generator/simulation tests.

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <initializer_list>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>
#include "command_parser.hpp"
#include "csv_parser.hpp"
#include "matching_engine.hpp"
#include "order_book_reporter.hpp"
#include "order_book_snapshot.hpp"
#include "order_flow_generator.hpp"
#include "replay_runner.hpp"
#include "simulation_runner.hpp"
#include "trade_reporter.hpp"


// ============================================================
// Phase 4.4 regression tests
// ============================================================
namespace phase4_4 {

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
    EXPECT_TRUE(output.str().find(summary(1000, 950, 50, 627)) == 0);
}
TEST_F(TradeReporterTest, ZeroOrderSimulation) {
    reporter.report_simulation_result(SimulationResult{});
    EXPECT_TRUE(output.str().find(summary(0, 0, 0, 0)) == 0);
}
TEST_F(TradeReporterTest, AllOrdersRejected) {
    SimulationResult r{};
    r.total_orders = 100; r.rejected_orders = 100;
    reporter.report_simulation_result(r);
    EXPECT_TRUE(output.str().find(summary(100, 0, 100, 0)) == 0);
}
TEST_F(TradeReporterTest, MoreTradesThanOrders) {
    SimulationResult r{};
    r.total_orders = 10; r.accepted_orders = 10; r.total_trades = 25;
    reporter.report_simulation_result(r);
    EXPECT_TRUE(output.str().find(summary(10, 10, 0, 25)) == 0);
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
    const std::string expected_prefix = line2 + line3 + summary(5, 5, 0, 2);
    EXPECT_EQ(output.str().find(expected_prefix), 0);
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
    const auto summary_output = summary(2, 2, 0, 2);
    EXPECT_TRUE(s.output.str().find(summary_output) == 0);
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
    EXPECT_TRUE(s.output.str().find(first_new + second_new + summary(2, 2, 0, 2)) == 0);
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
    EXPECT_TRUE(s.output.str().find(summary(0, 0, 0, 0)) == 0);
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

} // namespace phase4_4


// ============================================================
// Phase 4.5 regression tests
// ============================================================
namespace phase4_5 {

using namespace trading;
using namespace trading::simulator;

namespace {
Order make_order(OrderId id, Side side, Price price, Quantity qty) {
    Order o{};
    o.orderid = id;
    o.side = side;
    o.price = price;
    o.quantity = qty;
    return o;
}

void seed_book(Engine& engine) {
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, 95, 200)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(2, Side::Sell, 110, 150)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(3, Side::Buy, 100, 40)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(4, Side::Sell, 105, 30)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(5, Side::Buy, 100, 60)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(6, Side::Sell, 105, 70)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(7, Side::Buy, 85, 25)).accepted);
}

template<class Level>
void expect_level(const Level& level, Price price, Quantity qty, std::size_t count) {
    EXPECT_EQ(level.price, price);
    EXPECT_EQ(level.total_quantity, qty);
    EXPECT_EQ(level.order_count, count);
}

using Row = std::tuple<Price, Quantity, std::size_t>;
using Rows = std::vector<Row>;

bool read_level(const std::string& text, Row& row) {
    std::istringstream in(text);
    Price p{};
    Quantity q{};
    std::size_t n{};
    if (!(in >> p >> q >> n)) return false;
    in >> std::ws;
    if (!in.eof()) return false;
    row = {p, q, n};
    return true;
}

// Parse numeric table cells independently of column widths or padding.
std::pair<Rows, Rows> table_rows(const std::string& text) {
    std::pair<Rows, Rows> rows;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        const auto sep = line.find('|');
        if (sep == std::string::npos) continue;
        Row row{};
        if (read_level(line.substr(0, sep), row)) rows.first.push_back(row);
        if (read_level(line.substr(sep + 1), row)) rows.second.push_back(row);
    }
    return rows;
}

void expect_text(const std::string& output, const std::string& text) {
    EXPECT_NE(output.find(text), std::string::npos) << output;
}

void expect_absent(const std::string& output, const std::string& text) {
    EXPECT_EQ(output.find(text), std::string::npos) << output;
}

std::size_t occurrences(const std::string& output, const std::string& text) {
    std::size_t count = 0;
    for (std::size_t pos = 0; (pos = output.find(text, pos)) != std::string::npos; pos += text.size())
        ++count;
    return count;
}
} // namespace

// 4.5.3: Snapshot extraction
TEST(OrderBookSnapshotTest, EmptyBook) {
    Engine engine;
    const auto s = engine.order_book().snapshot(5);
    EXPECT_TRUE(s.bids.empty());
    EXPECT_TRUE(s.asks.empty());
}

TEST(OrderBookSnapshotTest, ZeroDepth) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    const auto s = engine.order_book().snapshot(0);
    EXPECT_TRUE(s.bids.empty());
    EXPECT_TRUE(s.asks.empty());
}

TEST(OrderBookSnapshotTest, AggregatesAllOrdersAtBestPrices) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    const auto s = engine.order_book().snapshot(1);
    ASSERT_EQ(s.bids.size(), 1u);
    ASSERT_EQ(s.asks.size(), 1u);
    expect_level(s.bids.front(), 100, 100, 2);
    expect_level(s.asks.front(), 105, 100, 2);
}

TEST(OrderBookSnapshotTest, DepthTwoPreservesPricePriority) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    const auto s = engine.order_book().snapshot(2);
    ASSERT_EQ(s.bids.size(), 2u);
    ASSERT_EQ(s.asks.size(), 2u);
    expect_level(s.bids[0], 100, 100, 2);
    expect_level(s.bids[1], 95, 200, 1);
    expect_level(s.asks[0], 105, 100, 2);
    expect_level(s.asks[1], 110, 150, 1);
}

TEST(OrderBookSnapshotTest, OversizedDepthReturnsAllAvailableLevels) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    const auto s = engine.order_book().snapshot(std::numeric_limits<std::size_t>::max());
    ASSERT_EQ(s.bids.size(), 3u);
    ASSERT_EQ(s.asks.size(), 2u);
    expect_level(s.bids[2], 85, 25, 1); // gap at 90 is not a level
}

TEST(OrderBookSnapshotTest, OnlyBids) {
    Engine engine;
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, 100, 40)).accepted);
    const auto s = engine.order_book().snapshot(5);
    ASSERT_EQ(s.bids.size(), 1u);
    EXPECT_TRUE(s.asks.empty());
    expect_level(s.bids[0], 100, 40, 1);
}

TEST(OrderBookSnapshotTest, OnlyAsks) {
    Engine engine;
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Sell, 105, 70)).accepted);
    const auto s = engine.order_book().snapshot(5);
    ASSERT_EQ(s.asks.size(), 1u);
    EXPECT_TRUE(s.bids.empty());
    expect_level(s.asks[0], 105, 70, 1);
}

TEST(OrderBookSnapshotTest, CancellationUpdatesQuantityAndCount) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    ASSERT_TRUE(engine.cancel_order(3));
    const auto s = engine.order_book().snapshot(1);
    ASSERT_EQ(s.bids.size(), 1u);
    expect_level(s.bids[0], 100, 60, 1);
}

TEST(OrderBookSnapshotTest, RemovingBestLevelPromotesNextLevel) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    ASSERT_TRUE(engine.cancel_order(3));
    ASSERT_TRUE(engine.cancel_order(5));
    const auto s = engine.order_book().snapshot(1);
    ASSERT_EQ(s.bids.size(), 1u);
    expect_level(s.bids[0], 95, 200, 1);
}

TEST(OrderBookSnapshotTest, PartialFillUpdatesRestingQuantity) {
    Engine engine;
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Sell, 105, 100)).accepted);
    const auto r = engine.process_order(make_order(2, Side::Buy, 105, 35));
    ASSERT_TRUE(r.accepted);
    ASSERT_EQ(r.trades.size(), 1u);
    const auto s = engine.order_book().snapshot(1);
    ASSERT_EQ(s.asks.size(), 1u);
    EXPECT_TRUE(s.bids.empty());
    expect_level(s.asks[0], 105, 65, 1);
}

TEST(OrderBookSnapshotTest, FullFillRemovesLevel) {
    Engine engine;
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Sell, 105, 100)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(2, Side::Buy, 105, 100)).accepted);
    const auto s = engine.order_book().snapshot(5);
    EXPECT_TRUE(s.bids.empty());
    EXPECT_TRUE(s.asks.empty());
}

TEST(OrderBookSnapshotTest, CapturedSnapshotRemainsIndependent) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    const auto old = engine.order_book().snapshot(1);
    ASSERT_TRUE(engine.cancel_order(3));
    const auto current = engine.order_book().snapshot(1);
    ASSERT_EQ(old.bids.size(), 1u);
    ASSERT_EQ(current.bids.size(), 1u);
    expect_level(old.bids[0], 100, 100, 2);
    expect_level(current.bids[0], 100, 60, 1);
}

TEST(OrderBookSnapshotTest, MaximumAggregateQuantityIsValid) {
    Engine engine;
    const auto max = std::numeric_limits<Quantity>::max();
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, 100, max - 1)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(2, Side::Buy, 100, 1)).accepted);
    const auto s = engine.order_book().snapshot(1);
    ASSERT_EQ(s.bids.size(), 1u);
    expect_level(s.bids[0], 100, max, 2);
}

TEST(OrderBookSnapshotTest, BidAggregateOverflowThrowsAndBookSurvives) {
    Engine engine;
    const auto max = std::numeric_limits<Quantity>::max();
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, 100, max)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(2, Side::Buy, 100, 1)).accepted);
    EXPECT_THROW(engine.order_book().snapshot(1), std::overflow_error);
    ASSERT_TRUE(engine.cancel_order(2));
    const auto s = engine.order_book().snapshot(1);
    ASSERT_EQ(s.bids.size(), 1u);
    expect_level(s.bids[0], 100, max, 1);
}

TEST(OrderBookSnapshotTest, AskAggregateOverflowThrows) {
    Engine engine;
    const auto max = std::numeric_limits<Quantity>::max();
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Sell, 105, max)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(2, Side::Sell, 105, 1)).accepted);
    EXPECT_THROW(engine.order_book().snapshot(1), std::overflow_error);
}

TEST(OrderBookSnapshotTest, DoesNotAggregateLevelsBeyondRequestedDepth) {
    Engine engine;
    const auto max = std::numeric_limits<Quantity>::max();
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, 100, 10)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(2, Side::Buy, 95, max)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(3, Side::Buy, 95, 1)).accepted);
    EXPECT_NO_THROW(engine.order_book().snapshot(0));
    EXPECT_NO_THROW(engine.order_book().snapshot(1));
    EXPECT_THROW(engine.order_book().snapshot(2), std::overflow_error);
}

// 4.5.4: Reporter. No requirements from deferred advanced formatting task.
TEST(OrderBookReporterTest, BestShowsAggregatedTopOfBook) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_best(engine.order_book().snapshot(5));
    expect_text(out.str(), "Best Bid: 100 | Qty: 100 | Orders: 2");
    expect_text(out.str(), "Best Ask: 105 | Qty: 100 | Orders: 2");
    expect_text(out.str(), "Spread: 5");
    expect_text(out.str(), "Mid-Price: 102.5");
    EXPECT_TRUE(table_rows(out.str()).first.empty());
    EXPECT_TRUE(table_rows(out.str()).second.empty());
}

TEST(OrderBookReporterTest, EmptyBestShowsUnavailableMetrics) {
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    const Orderbooksnapshot s{};
    reporter.report_best(s);
    for (const char* text : {"Best Bid: N/A", "Best Ask: N/A", "Spread: N/A", "Mid-Price: N/A"})
        expect_text(out.str(), text);
    EXPECT_FALSE(reporter.spread(s).has_value());
    EXPECT_FALSE(reporter.midprice(s).has_value());
}

TEST(OrderBookReporterTest, EmptyDepthTable) {
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_snapshot(Orderbooksnapshot{});
    expect_text(out.str(), "ORDER BOOK");
    expect_text(out.str(), "Best Bid: N/A");
    expect_text(out.str(), "Best Ask: N/A");
    expect_text(out.str(), "Spread: N/A");
    expect_text(out.str(), "Mid-Price: N/A");
    EXPECT_TRUE(table_rows(out.str()).first.empty());
    EXPECT_TRUE(table_rows(out.str()).second.empty());
}

TEST(OrderBookReporterTest, OnlyBids) {
    Engine engine;
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, 100, 40)).accepted);
    const auto s = engine.order_book().snapshot(5);
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_snapshot(s);
    const auto rows = table_rows(out.str());
    const Rows expected{{100, 40, 1}};
    EXPECT_EQ(rows.first, expected);
    EXPECT_TRUE(rows.second.empty());
    expect_text(out.str(), "Best Ask: N/A");
    expect_text(out.str(), "Spread: N/A");
    EXPECT_FALSE(reporter.midprice(s).has_value());
}

TEST(OrderBookReporterTest, OnlyAsks) {
    Engine engine;
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Sell, 105, 70)).accepted);
    const auto s = engine.order_book().snapshot(5);
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_snapshot(s);
    const auto rows = table_rows(out.str());
    const Rows expected{{105, 70, 1}};
    EXPECT_TRUE(rows.first.empty());
    EXPECT_EQ(rows.second, expected);
    expect_text(out.str(), "Best Bid: N/A");
    expect_text(out.str(), "Mid-Price: N/A");
    EXPECT_FALSE(reporter.spread(s).has_value());
}

TEST(OrderBookReporterTest, UnequalDepthMoreBids) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_snapshot(engine.order_book().snapshot(5));
    const auto rows = table_rows(out.str());
    const Rows expected_bids{{100, 100, 2}, {95, 200, 1}, {85, 25, 1}};
    const Rows expected_asks{{105, 100, 2}, {110, 150, 1}};
    EXPECT_EQ(rows.first, expected_bids);
    EXPECT_EQ(rows.second, expected_asks);
}

TEST(OrderBookReporterTest, UnequalDepthMoreAsks) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    ASSERT_TRUE(engine.cancel_order(7));
    ASSERT_TRUE(engine.process_order(make_order(8, Side::Sell, 115, 50)).accepted);
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_snapshot(engine.order_book().snapshot(5));
    const auto rows = table_rows(out.str());
    const Rows expected_bids{{100, 100, 2}, {95, 200, 1}};
    const Rows expected_asks{{105, 100, 2}, {110, 150, 1}, {115, 50, 1}};
    EXPECT_EQ(rows.first, expected_bids);
    EXPECT_EQ(rows.second, expected_asks);
}

TEST(OrderBookReporterTest, DepthOneTableContainsOnlyBestLevels) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_snapshot(engine.order_book().snapshot(1));
    const auto rows = table_rows(out.str());
    const Rows bids{{100, 100, 2}}, asks{{105, 100, 2}};
    EXPECT_EQ(rows.first, bids);
    EXPECT_EQ(rows.second, asks);
}

TEST(OrderBookReporterTest, IndependentOutputStreams) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    std::ostringstream first, second;
    const Orderbookreporter a(first), b(second);
    a.report_best(engine.order_book().snapshot(1));
    EXPECT_TRUE(second.str().empty());
    b.report_snapshot(engine.order_book().snapshot(2));
    expect_text(first.str(), "TOP OF BOOK");
    expect_absent(first.str(), "ORDER BOOK");
    expect_text(second.str(), "ORDER BOOK");
    expect_absent(second.str(), "TOP OF BOOK");
}

TEST(OrderBookReporterTest, ZeroSpreadIsPresentNotMissing) {
    // Synthetic snapshot: the matching engine would normally remove a locked book.
    Orderbooksnapshot s{};
    s.bids.resize(1);
    s.asks.resize(1);
    s.bids[0].price = 100;
    s.asks[0].price = 100;
    s.bids[0].total_quantity = s.asks[0].total_quantity = 1;
    s.bids[0].order_count = s.asks[0].order_count = 1;
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    const auto spread = reporter.spread(s);
    ASSERT_TRUE(spread.has_value());
    EXPECT_EQ(*spread, 0);
    reporter.report_best(s);
    expect_text(out.str(), "Spread: 0");
}

TEST(OrderBookReporterTest, FractionalMidpoint) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    const auto s = engine.order_book().snapshot(1);
    const auto spread = reporter.spread(s);
    const auto mid = reporter.midprice(s);
    ASSERT_TRUE(spread.has_value());
    ASSERT_TRUE(mid.has_value());
    EXPECT_EQ(*spread, 5);
    EXPECT_DOUBLE_EQ(*mid, 102.5);
}

TEST(OrderBookReporterTest, LargePricesDoNotOverflowMidpoint) {
    Engine engine;
    const Price max = std::numeric_limits<Price>::max();
    const Price ask = max - max % 5;
    const Price bid = ask - 5;
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, bid, 1)).accepted);
    ASSERT_TRUE(engine.process_order(make_order(2, Side::Sell, ask, 1)).accepted);
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    const auto s = engine.order_book().snapshot(1);
    const auto spread = reporter.spread(s);
    const auto mid = reporter.midprice(s);
    ASSERT_TRUE(spread.has_value());
    ASSERT_TRUE(mid.has_value());
    EXPECT_EQ(*spread, 5);
    EXPECT_TRUE(std::isfinite(*mid));
    EXPECT_DOUBLE_EQ(*mid, static_cast<double>(bid) + 2.5);
}

TEST(OrderBookReporterTest, MaximumQuantityPrintedWithoutTruncation) {
    Engine engine;
    const auto max = std::numeric_limits<Quantity>::max();
    ASSERT_TRUE(engine.process_order(make_order(1, Side::Buy, 100, max)).accepted);
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_snapshot(engine.order_book().snapshot(1));
    const Rows expected{{100, max, 1}};
    EXPECT_EQ(table_rows(out.str()).first, expected);
}

TEST(OrderBookReporterTest, RepeatedReportsDoNotRetainOldMarketState) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_best(engine.order_book().snapshot(1));
    ASSERT_TRUE(engine.cancel_order(3));
    reporter.report_best(engine.order_book().snapshot(1));
    EXPECT_EQ(occurrences(out.str(), "Best Bid: 100 | Qty: 100 | Orders: 2"), 1u);
    EXPECT_EQ(occurrences(out.str(), "Best Bid: 100 | Qty: 60 | Orders: 1"), 1u);
}

// 4.5.6: Parser. The 100-level operational cap belongs to main.cpp.
TEST(BookParserTest, DefaultDepth) {
    const auto r = parse_command("BOOK");
    ASSERT_TRUE(r.success);
    EXPECT_EQ(r.command.commandtype, Commandtype::Book);
    EXPECT_EQ(r.command.depth, 5u);
}

TEST(BookParserTest, ExplicitDepth) {
    const auto r = parse_command("BOOK 10");
    ASSERT_TRUE(r.success);
    EXPECT_EQ(r.command.commandtype, Commandtype::Book);
    EXPECT_EQ(r.command.depth, 10u);
}

TEST(BookParserTest, MixedCaseAndWhitespace) {
    const auto r = parse_command("  bOoK\t20  ");
    ASSERT_TRUE(r.success);
    EXPECT_EQ(r.command.commandtype, Commandtype::Book);
    EXPECT_EQ(r.command.depth, 20u);
}

TEST(BookParserTest, ZeroDepthRejected) {
    EXPECT_FALSE(parse_command("BOOK 0").success);
}
TEST(BookParserTest, NegativeDepthRejected) {
    EXPECT_FALSE(parse_command("BOOK -5").success);
}
TEST(BookParserTest, FractionalDepthRejected) {
    EXPECT_FALSE(parse_command("BOOK 2.5").success);
}
TEST(BookParserTest, NonNumericDepthRejected) {
    EXPECT_FALSE(parse_command("BOOK ABC").success);
    EXPECT_FALSE(parse_command("BOOK 10abc").success);
}
TEST(BookParserTest, ExtraArgumentsRejected) {
    EXPECT_FALSE(parse_command("BOOK 10 EXTRA").success);
}
TEST(BookParserTest, DepthIntegerOverflowRejected) {
    const auto max = std::to_string(std::numeric_limits<std::size_t>::max());
    EXPECT_FALSE(parse_command("BOOK " + max + "0").success);
}
TEST(BookParserTest, LargestRepresentableDepthParses) {
    const auto max = std::numeric_limits<std::size_t>::max();
    const auto r = parse_command("BOOK " + std::to_string(max));
    ASSERT_TRUE(r.success);
    EXPECT_EQ(r.command.depth, max);
}
TEST(BookParserTest, OperationalLimitIsNotParserPolicy) {
    const auto r = parse_command("BOOK 101");
    ASSERT_TRUE(r.success);
    EXPECT_EQ(r.command.depth, 101u);
}
TEST(BookParserTest, BestCommand) {
    const auto r = parse_command("BEST");
    ASSERT_TRUE(r.success);
    EXPECT_EQ(r.command.commandtype, Commandtype::Best);
}
TEST(BookParserTest, BestMixedCaseAndWhitespace) {
    const auto r = parse_command(" \tBeSt   ");
    ASSERT_TRUE(r.success);
    EXPECT_EQ(r.command.commandtype, Commandtype::Best);
}
TEST(BookParserTest, BestRejectsArguments) {
    EXPECT_FALSE(parse_command("BEST 1").success);
    EXPECT_FALSE(parse_command("BEST EXTRA").success);
}

// Component integration: read-only observation must not affect matching.
TEST(BookIntegrationTest, ReportingDoesNotChangeBookOrTradeHistory) {
    Engine engine;
    ASSERT_NO_FATAL_FAILURE(seed_book(engine));
    const auto before = engine.order_book().snapshot(10);
    const auto count = engine.trading_history().size();
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_best(engine.order_book().snapshot(1));
    reporter.report_snapshot(before);
    const auto after = engine.order_book().snapshot(10);
    ASSERT_EQ(after.bids.size(), before.bids.size());
    ASSERT_EQ(after.asks.size(), before.asks.size());
    for (std::size_t i = 0; i < before.bids.size(); ++i)
        expect_level(after.bids[i], before.bids[i].price, before.bids[i].total_quantity, before.bids[i].order_count);
    for (std::size_t i = 0; i < before.asks.size(); ++i)
        expect_level(after.asks[i], before.asks[i].price, before.asks[i].total_quantity, before.asks[i].order_count);
    EXPECT_EQ(engine.trading_history().size(), count);
}

TEST(BookIntegrationTest, ReportingDoesNotDisturbFifoPriority) {
    Engine observed, baseline;
    ASSERT_NO_FATAL_FAILURE(seed_book(observed));
    ASSERT_NO_FATAL_FAILURE(seed_book(baseline));
    std::ostringstream out;
    const Orderbookreporter reporter(out);
    reporter.report_best(observed.order_book().snapshot(1));
    reporter.report_snapshot(observed.order_book().snapshot(5));
    const auto incoming = make_order(8, Side::Buy, 105, 50);
    const auto a = observed.process_order(incoming);
    const auto b = baseline.process_order(incoming);
    ASSERT_TRUE(a.accepted);
    ASSERT_TRUE(b.accepted);
    ASSERT_EQ(a.trades.size(), 2u);
    ASSERT_EQ(b.trades.size(), 2u);
    EXPECT_EQ(a.trades[0].ask_order_Id, 4u);
    EXPECT_EQ(a.trades[0].quantity, 30u);
    EXPECT_EQ(a.trades[1].ask_order_Id, 6u);
    EXPECT_EQ(a.trades[1].quantity, 20u);
    EXPECT_EQ(a.remaining_quantity, b.remaining_quantity);
    for (std::size_t i = 0; i < a.trades.size(); ++i) {
        EXPECT_EQ(a.trades[i].buy_order_Id, b.trades[i].buy_order_Id);
        EXPECT_EQ(a.trades[i].ask_order_Id, b.trades[i].ask_order_Id);
        EXPECT_EQ(a.trades[i].price, b.trades[i].price);
        EXPECT_EQ(a.trades[i].quantity, b.trades[i].quantity);
    }
}

} // namespace phase4_5


// ============================================================
// Phase 4.6 regression tests
// ============================================================
namespace phase4_6 {

using namespace trading;
using namespace trading::simulator;
using namespace std::chrono_literals;

namespace {
Order order(OrderId id, Side side, Quantity q) {
    Order o{}; o.orderid = id; o.side = side; o.price = 100; o.quantity = q;
    return o;
}
OrderFlowConfig config(Quantity q = 10) {
    OrderFlowConfig c{};
    c.reference_price = 100; c.min_offset = c.max_offset = 0;
    c.min_quantity = c.max_quantity = q; c.buy_prob = 1.0;
    c.starting_Id = 1001; c.seed = 42;
    return c;
}
void contains(const std::string& actual, const std::string& expected) {
    EXPECT_NE(actual.find(expected), std::string::npos) << actual;
}
}

TEST(SimulationMetricsTest, ThroughputModeDoesNotCollectSamples) {
    Engine e; OrderFlowGenerator g(config()); SimulationRunner r(g,e);
    const auto x = r.run(100, MeasurementMode::Throughput);
    EXPECT_EQ(x.total_orders, 100u); EXPECT_EQ(x.accepted_orders, 100u);
    EXPECT_EQ(x.rejected_orders, 0u); EXPECT_EQ(x.total_trades, 0u);
    EXPECT_TRUE(x.latency_samples.empty());
    ASSERT_TRUE(x.total_traded_volume); EXPECT_EQ(*x.total_traded_volume, 0u);
    EXPECT_GE(x.elapsed, 0ns);
}
TEST(SimulationMetricsTest, LatencyModeCollectsOneSamplePerOrder) {
    Engine e; OrderFlowGenerator g(config()); SimulationRunner r(g,e);
    const auto x = r.run(100, MeasurementMode::Latency);
    ASSERT_EQ(x.latency_samples.size(), 100u);
    for (auto sample : x.latency_samples) EXPECT_GE(sample, 0ns);
    EXPECT_GE(x.elapsed, 0ns);
}
TEST(SimulationMetricsTest, ZeroOrdersBothModes) {
    Engine e; OrderFlowGenerator g(config()); SimulationRunner r(g,e);
    for (auto mode : {MeasurementMode::Throughput, MeasurementMode::Latency}) {
        const auto x = r.run(0, mode);
        EXPECT_EQ(x.total_orders, 0u); EXPECT_EQ(x.total_trades, 0u);
        EXPECT_TRUE(x.latency_samples.empty()); ASSERT_TRUE(x.total_traded_volume);
        EXPECT_EQ(*x.total_traded_volume, 0u); EXPECT_GE(x.elapsed, 0ns);
    }
}
TEST(SimulationMetricsTest, MultiFillVolumeAndHistoryExcludeEarlierTrades) {
    Engine e;
    ASSERT_TRUE(e.process_order(order(1, Side::Sell, 2)).accepted);
    ASSERT_TRUE(e.process_order(order(2, Side::Buy, 2)).accepted);
    ASSERT_TRUE(e.process_order(order(3, Side::Sell, 4)).accepted);
    ASSERT_TRUE(e.process_order(order(4, Side::Sell, 8)).accepted);
    OrderFlowGenerator g(config()); SimulationRunner r(g,e);
    const auto x = r.run(1, MeasurementMode::Latency);
    EXPECT_EQ(x.total_trades, 2u); ASSERT_TRUE(x.total_traded_volume);
    EXPECT_EQ(*x.total_traded_volume, 10u); EXPECT_EQ(e.trading_history().size(), 3u);
    const auto y = r.run(1);
    EXPECT_EQ(y.total_trades, 1u); ASSERT_TRUE(y.total_traded_volume);
    EXPECT_EQ(*y.total_traded_volume, 2u); EXPECT_TRUE(y.latency_samples.empty());
}
TEST(SimulationMetricsTest, RejectedOrderStillGetsLatencySample) {
    Engine e; ASSERT_TRUE(e.process_order(order(1001, Side::Buy, 1)).accepted);
    OrderFlowGenerator g(config()); SimulationRunner r(g,e);
    const auto x = r.run(2, MeasurementMode::Latency);
    EXPECT_EQ(x.accepted_orders, 1u); EXPECT_EQ(x.rejected_orders, 1u);
    EXPECT_EQ(x.latency_samples.size(), 2u);
}
TEST(SimulationMetricsTest, MeasurementModeDoesNotChangeExecution) {
    Engine a,b; OrderFlowGenerator ga(config()),gb(config());
    ASSERT_TRUE(a.process_order(order(1, Side::Sell, 35)).accepted);
    ASSERT_TRUE(b.process_order(order(1, Side::Sell, 35)).accepted);
    SimulationRunner ra(ga,a), rb(gb,b);
    const auto x=ra.run(5, MeasurementMode::Throughput);
    const auto y=rb.run(5, MeasurementMode::Latency);
    EXPECT_EQ(x.total_orders,y.total_orders); EXPECT_EQ(x.accepted_orders,y.accepted_orders);
    EXPECT_EQ(x.rejected_orders,y.rejected_orders); EXPECT_EQ(x.total_trades,y.total_trades);
    EXPECT_EQ(x.total_traded_volume,y.total_traded_volume);
    const auto& ah=a.trading_history(); const auto& bh=b.trading_history();
    ASSERT_EQ(ah.size(),bh.size());
    for (std::size_t i=0;i<ah.size();++i) {
        EXPECT_EQ(ah[i].buy_order_Id,bh[i].buy_order_Id);
        EXPECT_EQ(ah[i].ask_order_Id,bh[i].ask_order_Id);
        EXPECT_EQ(ah[i].price,bh[i].price); EXPECT_EQ(ah[i].quantity,bh[i].quantity);
    }
}

TEST(LatencyStatsTest, EmptyInput) {
    EXPECT_FALSE(SimulationRunner::calculate_latency_stats({}).has_value());
}
TEST(LatencyStatsTest, SingleSample) {
    const auto s=SimulationRunner::calculate_latency_stats({42ns});
    ASSERT_TRUE(s); EXPECT_EQ(s->sample_count,1u); EXPECT_EQ(s->minimum,42ns);
    EXPECT_EQ(s->maximum,42ns); EXPECT_EQ(s->p50,42ns); EXPECT_EQ(s->p95,42ns);
    EXPECT_EQ(s->p99,42ns); EXPECT_EQ(s->p999,42ns); EXPECT_DOUBLE_EQ(s->mean_ns,42.0);
}
TEST(LatencyStatsTest, UnsortedInputNearestRankAndNoMutation) {
    const std::vector<std::chrono::nanoseconds> samples{40ns,10ns,30ns,20ns};
    auto input=samples;
    const auto s=SimulationRunner::calculate_latency_stats(input);
    ASSERT_TRUE(s); EXPECT_EQ(input,samples); EXPECT_EQ(s->sample_count,4u);
    EXPECT_EQ(s->minimum,10ns); EXPECT_EQ(s->maximum,40ns);
    EXPECT_EQ(s->p50,20ns); EXPECT_EQ(s->p95,40ns); EXPECT_EQ(s->p99,40ns);
    EXPECT_EQ(s->p999,40ns); EXPECT_DOUBLE_EQ(s->mean_ns,25.0);
}
TEST(LatencyStatsTest, PercentileBoundariesAtOneThousand) {
    std::vector<std::chrono::nanoseconds> samples;
    for(int i=1000;i>=1;--i) samples.emplace_back(i);
    const auto s=SimulationRunner::calculate_latency_stats(samples);
    ASSERT_TRUE(s); EXPECT_EQ(s->p50,500ns); EXPECT_EQ(s->p95,950ns);
    EXPECT_EQ(s->p99,990ns); EXPECT_EQ(s->p999,999ns); EXPECT_DOUBLE_EQ(s->mean_ns,500.5);
}
TEST(LatencyStatsTest, ZeroAndRepeatedSamples) {
    const auto s=SimulationRunner::calculate_latency_stats({0ns,0ns,0ns,4ns});
    ASSERT_TRUE(s); EXPECT_EQ(s->minimum,0ns); EXPECT_EQ(s->p50,0ns);
    EXPECT_EQ(s->maximum,4ns); EXPECT_DOUBLE_EQ(s->mean_ns,1.0);
}
TEST(LatencyStatsTest, MeanDoesNotOverflowIntegerAccumulator) {
    const auto max=std::chrono::nanoseconds::max();
    const auto s=SimulationRunner::calculate_latency_stats({max,max,max});
    ASSERT_TRUE(s); EXPECT_DOUBLE_EQ(s->mean_ns,static_cast<double>(max.count()));
    EXPECT_EQ(s->maximum,max);
}

TEST(SimulationReportMetricsTest, FixedDurationAndRates) {
    SimulationResult r{}; r.total_orders=100; r.accepted_orders=80;
    r.rejected_orders=20; r.total_trades=50; r.total_traded_volume=250; r.elapsed=1s;
    std::ostringstream out; TradeReporter reporter(out); reporter.report_simulation_result(r);
    contains(out.str(),"Total trade volume: 250"); contains(out.str(),"Acceptance rate: 80%");
    contains(out.str(),"Rejection rate: 20%"); contains(out.str(),"Average trade quantity: 5");
    contains(out.str(),"Order throughput: 100 orders/sec");
    // Regression: trade throughput is not order throughput.
    contains(out.str(),"Trade throughput: 50 trades/sec");
}
TEST(SimulationReportMetricsTest, EmptyRunAndOverflowVolume) {
    SimulationResult r{}; r.total_traded_volume=std::nullopt;
    std::ostringstream out; TradeReporter reporter(out); reporter.report_simulation_result(r);
    contains(out.str(),"Total trade volume: N/A"); contains(out.str(),"Average trade quantity: N/A");
    contains(out.str(),"Acceptance rate: N/A"); contains(out.str(),"Order throughput: N/A");
}
TEST(SimulationMetricsTest, VolumeOverflowDoesNotStopRun) {
    const auto max = std::numeric_limits<Quantity>::max();
    Engine e;
    auto sell = order(1, Side::Sell, max); sell.price = 95;
    ASSERT_TRUE(e.process_order(sell).accepted);
    ASSERT_TRUE(e.process_order(order(2, Side::Sell, 1)).accepted);
    OrderFlowGenerator g(config(max)); SimulationRunner r(g,e);
    const auto x = r.run(2);
    EXPECT_EQ(x.accepted_orders, 2u); EXPECT_EQ(x.total_trades, 2u);
    EXPECT_FALSE(x.total_traded_volume.has_value());
    EXPECT_EQ(e.trading_history().size(), 2u);
}

} // namespace phase4_6


// ============================================================
// Phase 4.7 regression tests
// ============================================================
namespace phase4_7 {

using namespace trading;
using namespace trading::simulator;
using namespace std::chrono_literals;
namespace fs = std::filesystem;

namespace {
constexpr auto header = "sequence,timestamp_ns,event,order_id,side,price,quantity";
fs::path dataset(const char* name) {
#ifdef PHASE4_REPLAY_DIR
    return fs::path(PHASE4_REPLAY_DIR) / name;
#else
    return fs::path(__FILE__).parent_path().parent_path() / "data" / "replay" / name;
#endif
}
// Use the actual CsvParser member API rather than a namespace-level loader.
std::vector<MarketEvent> load_test_csv(const fs::path& path) {
    CsvParser parser{};
    return parser.load_csv(path);
}

// Accept either a public CsvParser::parse_event or the original free function.
// The dependent fallback is instantiated only when the member is unavailable.
template<class Line, class Parser = CsvParser>
MarketEvent parse_test_event(Line&& line) {
    if constexpr (requires(Parser& parser) {
        parser.parse_event(std::forward<Line>(line));
    }) {
        Parser parser{};
        return parser.parse_event(std::forward<Line>(line));
    } else {
        return parse_event(std::forward<Line>(line));
    }
}
void contains(const std::string& actual, const std::string& expected) {
    EXPECT_NE(actual.find(expected), std::string::npos) << actual;
}
void expect_bad_file(const fs::path& path, const std::string& message) {
    try { (void)load_test_csv(path); ADD_FAILURE() << "Expected rejection: " << path; }
    catch (const std::exception& e) { contains(e.what(), message); }
}
void invariants(const ReplayResult& r) {
    EXPECT_EQ(r.total_events, r.total_adds + r.total_cancels);
    EXPECT_EQ(r.total_adds, r.accepted_orders + r.rejected_orders);
    EXPECT_EQ(r.total_cancels, r.successful_cancels + r.failed_cancels);
    EXPECT_GE(r.elapsed, 0ns);
}
void expect_trade(const trade& t, OrderId buy, OrderId sell, Price p, Quantity q) {
    EXPECT_EQ(t.buy_order_Id,buy); EXPECT_EQ(t.ask_order_Id,sell);
    EXPECT_EQ(t.price,p); EXPECT_EQ(t.quantity,q);
}
class CsvFileTest : public ::testing::Test {
protected:
    fs::path dir;
    void SetUp() override {
        const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
        for(unsigned i=0;i<1000;++i) {
            auto candidate=fs::temp_directory_path()/ ("trading_csv_"+std::to_string(stamp)+"_"+std::to_string(i));
            if(fs::create_directory(candidate)) {dir=std::move(candidate); return;}
        }
        FAIL() << "Could not create temporary test directory";
    }
    void TearDown() override { if(!dir.empty()) { std::error_code ec; fs::remove_all(dir,ec); } }
    fs::path write(const std::string& content) {
        auto path=dir/"events.csv";
        std::ofstream file(path,std::ios::binary); file << content; file.close();
        if(!file) throw std::runtime_error("Could not write CSV fixture");
        return path;
    }
};
}

TEST(CsvParserTest, AddBuyAndSell) {
    const auto a=parse_test_event("1,1000,ADD,101,BUY,100,50");
    EXPECT_EQ(a.sequence,1u); EXPECT_EQ(a.timestamp_ns,1000u);
    const auto* p=std::get_if<AddEvent>(&a.payload); ASSERT_NE(p,nullptr);
    EXPECT_EQ(p->order.orderid,101u); EXPECT_EQ(p->order.side,Side::Buy);
    EXPECT_EQ(p->order.price,100); EXPECT_EQ(p->order.quantity,50u);
    const auto b=parse_test_event("2,1000,ADD,102,SELL,105,30");
    ASSERT_TRUE(std::holds_alternative<AddEvent>(b.payload));
    EXPECT_EQ(std::get<AddEvent>(b.payload).order.side,Side::Sell);
}
TEST(CsvParserTest, CancelPreservesTrailingEmptyFields) {
    const auto e=parse_test_event("4,1000,CANCEL,101,,,");
    ASSERT_TRUE(std::holds_alternative<CancelEvent>(e.payload));
    EXPECT_EQ(std::get<CancelEvent>(e.payload).orderid,101u);
}
TEST(CsvParserTest, IntegerBounds) {
    const auto e=parse_test_event("18446744073709551615,18446744073709551615,ADD,18446744073709551615,BUY,9223372036854775807,18446744073709551615");
    const auto& o=std::get<AddEvent>(e.payload).order;
    EXPECT_EQ(e.sequence,std::numeric_limits<std::uint64_t>::max());
    EXPECT_EQ(e.timestamp_ns,std::numeric_limits<std::uint64_t>::max());
    EXPECT_EQ(o.orderid,std::numeric_limits<OrderId>::max());
    EXPECT_EQ(o.price,std::numeric_limits<Price>::max());
    EXPECT_EQ(o.quantity,std::numeric_limits<Quantity>::max());
    const auto negative=parse_test_event("1,0,ADD,1,BUY,-9223372036854775808,0");
    EXPECT_EQ(std::get<AddEvent>(negative.payload).order.price,std::numeric_limits<Price>::min());
}
TEST(CsvParserTest, SyntaxNotEngineValidation) {
    EXPECT_NO_THROW(parse_test_event("1,0,ADD,1,BUY,103,0"));
    EXPECT_NO_THROW(parse_test_event("2,0,ADD,1,SELL,-100,1"));
}
TEST(CsvParserTest, RejectsMalformedRecords) {
    for(const char* line : {"", ",,,,,,", "1,0,CANCEL,1,,", "1,0,CANCEL,1,,,,",
         "1,0,ADD,1,BUY,100,1,", "1,0,ADD,1,,100,1", "1,0,ADD,1,BID,100,1",
         "1,0,add,1,BUY,100,1", "1,0,ADD,1,buy,100,1", "1,0,MODIFY,1,BUY,100,1",
         "1,0,CANCEL,1,BUY,,", "1,0,CANCEL,1,,100,", "1,0,CANCEL,1,,,0",
         "1,0,ADD,1,BUY,,1", "1,0,ADD,1,BUY,100,", "1,0,ADD,1,BUY,100,-1",
         "-1,0,CANCEL,1,,,", "1,-1,CANCEL,1,,,", "1,0,CANCEL,-1,,,",
         "1,0,ADD,1,BUY,100x,1", "1,0,ADD,1,BUY,+100,1", "1,0,ADD,1,BUY, 100,1",
         "1,0,ADD,1,BUY,100,1.5", "1,0,ADD,1,BUY,\"100\",1"}) {
        SCOPED_TRACE(line); EXPECT_THROW(parse_test_event(line),std::invalid_argument);
    }
}
TEST(CsvParserTest, RejectsIntegerOverflow) {
    for(const char* line : {"18446744073709551616,0,CANCEL,1,,,",
         "1,18446744073709551616,CANCEL,1,,,", "1,0,CANCEL,18446744073709551616,,,",
         "1,0,ADD,1,BUY,9223372036854775808,1", "1,0,ADD,1,BUY,-9223372036854775809,1",
         "1,0,ADD,1,BUY,100,18446744073709551616"}) {
        SCOPED_TRACE(line); EXPECT_THROW(parse_test_event(line),std::out_of_range);
    }
}
TEST_F(CsvFileTest, HeaderOnlyIsEmpty) { EXPECT_TRUE(load_test_csv(write(header)).empty()); }
TEST_F(CsvFileTest, MissingFile) { EXPECT_THROW(load_test_csv(dir/"absent.csv"),std::runtime_error); }
TEST_F(CsvFileTest, EmptyFileAndWrongHeader) {
    EXPECT_THROW(load_test_csv(write("")),std::runtime_error);
    EXPECT_THROW(load_test_csv(write("wrong\n")),std::invalid_argument);
}
TEST_F(CsvFileTest, LfCrLfAndNoFinalNewline) {
    for(const std::string sep : {"\n","\r\n"}) {
        const auto x=load_test_csv(write(std::string(header)+sep+"1,0,ADD,1,BUY,100,1"+sep+"2,0,CANCEL,1,,,"));
        ASSERT_EQ(x.size(),2u); EXPECT_EQ(x[1].sequence,2u); EXPECT_EQ(x[1].timestamp_ns,0u);
    }
}
TEST_F(CsvFileTest, FirstSequenceMustBeOne) {
    expect_bad_file(write(std::string(header)+"\n2,0,CANCEL,1,,,\n"),"line 2: Expected sequence 1, received 2");
}
TEST_F(CsvFileTest, DuplicateSequenceRejected) {
    expect_bad_file(write(std::string(header)+"\n1,0,CANCEL,1,,,\n1,1,CANCEL,2,,,\n"),"line 3: Expected sequence 2, received 1");
}
TEST_F(CsvFileTest, BlankLineRejectedWithLineNumber) {
    expect_bad_file(write(std::string(header)+"\n1,0,CANCEL,1,,,\n\n"),"line 3:");
}
TEST_F(CsvFileTest, IntegerErrorHasLineNumber) {
    expect_bad_file(write(std::string(header)+"\n1,0,ADD,1,BUY,100,18446744073709551616\n"),"line 2:");
}
TEST(CsvDatasetTest, InvalidSequence) { expect_bad_file(dataset("invalid_sequence.csv"),"line 3: Expected sequence 2, received 3"); }
TEST(CsvDatasetTest, InvalidTimestamp) { expect_bad_file(dataset("invalid_timestamp.csv"),"line 3: Timestamp decreased from 2000 to 1000"); }
TEST(CsvDatasetTest, MalformedCancellation) { expect_bad_file(dataset("malformed_event.csv"),"line 3: CANCEL event must not contain side, price or quantity"); }

TEST(ReplayRunnerTest, BasicMatching) {
    Engine e; ReplayRunner runner(e); const auto r=runner.run(load_test_csv(dataset("basic_matching.csv")));
    invariants(r); EXPECT_EQ(r.total_events,6u); EXPECT_EQ(r.total_adds,4u); EXPECT_EQ(r.total_cancels,2u);
    EXPECT_EQ(r.accepted_orders,4u); EXPECT_EQ(r.rejected_orders,0u); EXPECT_EQ(r.successful_cancels,1u); EXPECT_EQ(r.failed_cancels,1u);
    EXPECT_EQ(r.total_trades,2u); ASSERT_TRUE(r.total_traded_volume); EXPECT_EQ(*r.total_traded_volume,30u);
    const auto& h=e.trading_history(); ASSERT_EQ(h.size(),2u);
    expect_trade(h[0],103,102,105,20); expect_trade(h[1],104,102,105,10);
    const auto s=e.order_book().snapshot(5); ASSERT_EQ(s.bids.size(),1u); EXPECT_TRUE(s.asks.empty());
    EXPECT_EQ(s.bids[0].price,105); EXPECT_EQ(s.bids[0].total_quantity,5u); EXPECT_EQ(s.bids[0].order_count,1u);
}
TEST(ReplayRunnerTest, FifoMatching) {
    Engine e; ReplayRunner runner(e); const auto r=runner.run(load_test_csv(dataset("fifo_matching.csv")));
    invariants(r); EXPECT_EQ(r.total_events,4u); EXPECT_EQ(r.accepted_orders,4u); EXPECT_EQ(r.total_trades,3u);
    ASSERT_TRUE(r.total_traded_volume); EXPECT_EQ(*r.total_traded_volume,60u);
    const auto& h=e.trading_history(); ASSERT_EQ(h.size(),3u);
    expect_trade(h[0],104,101,100,20); expect_trade(h[1],104,102,100,30); expect_trade(h[2],104,103,100,10);
    const auto s=e.order_book().snapshot(5); ASSERT_EQ(s.asks.size(),1u); EXPECT_TRUE(s.bids.empty());
    EXPECT_EQ(s.asks[0].price,100); EXPECT_EQ(s.asks[0].total_quantity,30u);
}
TEST(ReplayRunnerTest, PricePriorityAcrossLevels) {
    Engine e; ReplayRunner runner(e); const auto r=runner.run(load_test_csv(dataset("multi_level_matching.csv")));
    invariants(r); EXPECT_EQ(r.total_events,4u); EXPECT_EQ(r.accepted_orders,4u); EXPECT_EQ(r.total_trades,3u);
    ASSERT_TRUE(r.total_traded_volume); EXPECT_EQ(*r.total_traded_volume,70u);
    const auto& h=e.trading_history(); ASSERT_EQ(h.size(),3u);
    expect_trade(h[0],104,102,100,30); expect_trade(h[1],104,101,105,20); expect_trade(h[2],104,103,110,20);
    const auto s=e.order_book().snapshot(5); ASSERT_EQ(s.asks.size(),1u); EXPECT_TRUE(s.bids.empty());
    EXPECT_EQ(s.asks[0].price,110); EXPECT_EQ(s.asks[0].total_quantity,20u);
}
TEST(ReplayRunnerTest, RejectionsDoNotTerminateReplay) {
    Engine e; ReplayRunner runner(e); const auto r=runner.run(load_test_csv(dataset("rejected_events.csv")));
    invariants(r); EXPECT_EQ(r.total_events,7u); EXPECT_EQ(r.total_adds,4u); EXPECT_EQ(r.total_cancels,3u);
    EXPECT_EQ(r.accepted_orders,1u); EXPECT_EQ(r.rejected_orders,3u); EXPECT_EQ(r.successful_cancels,1u); EXPECT_EQ(r.failed_cancels,2u);
    EXPECT_EQ(r.total_trades,0u); ASSERT_TRUE(r.total_traded_volume); EXPECT_EQ(*r.total_traded_volume,0u);
    EXPECT_TRUE(e.order_book().empty());
}
TEST(ReplayRunnerTest, EmptyRunAndPersistentState) {
    Engine e; ReplayRunner runner(e); const auto events=load_test_csv(dataset("basic_matching.csv"));
    const auto r=runner.run(events); ASSERT_EQ(r.total_events,6u);
    const auto empty=runner.run({}); invariants(empty); EXPECT_EQ(empty.total_events,0u); EXPECT_EQ(empty.total_trades,0u);
    ASSERT_TRUE(empty.total_traded_volume); EXPECT_EQ(*empty.total_traded_volume,0u);
    EXPECT_EQ(e.trading_history().size(),2u);
    const auto follow=runner.run({parse_test_event("1,0,CANCEL,104,,,")});
    invariants(follow); EXPECT_EQ(follow.successful_cancels,1u); EXPECT_EQ(follow.total_trades,0u);
    EXPECT_TRUE(e.order_book().empty()); EXPECT_EQ(e.trading_history().size(),2u);
}
TEST(ReplayRunnerTest, OverflowVolumeDoesNotStopSubsequentEvents) {
    Engine e; ReplayRunner runner(e);
    const auto r=runner.run({parse_test_event("1,0,ADD,1,SELL,100,18446744073709551615"),
        parse_test_event("2,0,ADD,2,BUY,100,18446744073709551615"),
        parse_test_event("3,0,ADD,3,SELL,100,1"),parse_test_event("4,0,ADD,4,BUY,100,1"),
        parse_test_event("5,0,ADD,5,BUY,100,5"),parse_test_event("6,0,CANCEL,5,,,")});
    invariants(r); EXPECT_EQ(r.total_events,6u); EXPECT_EQ(r.accepted_orders,5u);
    EXPECT_EQ(r.total_trades,2u); EXPECT_FALSE(r.total_traded_volume.has_value());
    EXPECT_EQ(r.successful_cancels,1u); EXPECT_TRUE(e.order_book().empty());
}
TEST(ReplayRunnerTest, ExactlyMaximumVolumeIsRepresentable) {
    Engine e; ReplayRunner runner(e);
    const auto r=runner.run({parse_test_event("1,0,ADD,1,SELL,100,18446744073709551615"),
        parse_test_event("2,0,ADD,2,BUY,100,18446744073709551615")});
    ASSERT_TRUE(r.total_traded_volume); EXPECT_EQ(*r.total_traded_volume,std::numeric_limits<Quantity>::max());
}
TEST(ReplayRunnerTest, ReplayingSameDataOnFreshEnginesIsDeterministic) {
    Engine a,b; ReplayRunner ra(a),rb(b); const auto events=load_test_csv(dataset("fifo_matching.csv"));
    const auto x=ra.run(events), y=rb.run(events);
    EXPECT_EQ(x.total_events,y.total_events); EXPECT_EQ(x.accepted_orders,y.accepted_orders);
    EXPECT_EQ(x.total_trades,y.total_trades); EXPECT_EQ(x.total_traded_volume,y.total_traded_volume);
    const auto& ah=a.trading_history(); const auto& bh=b.trading_history(); ASSERT_EQ(ah.size(),bh.size());
    for(std::size_t i=0;i<ah.size();++i) expect_trade(ah[i],bh[i].buy_order_Id,bh[i].ask_order_Id,bh[i].price,bh[i].quantity);
}

TEST(ReplayReporterTest, DeterministicRatesAndThroughputs) {
    ReplayResult r{}; r.total_events=100; r.total_adds=80; r.total_cancels=20;
    r.accepted_orders=60; r.rejected_orders=20; r.successful_cancels=10; r.failed_cancels=10;
    r.total_trades=40; r.total_traded_volume=200; r.elapsed=1s;
    std::ostringstream out; TradeReporter reporter(out); reporter.report_replay_result(r);
    for(const char* text:{"Replay completed.","Total events: 100","Acceptance rate: 75%","Cancellation success rate: 50%",
        "Total traded volume: 200","Average trade quantity: 5","Event throughput: 100 events/sec",
        "ADD throughput: 80 orders/sec","CANCEL throughput: 20 cancels/sec","Trade throughput: 40 trades/sec"}) contains(out.str(),text);
}
TEST(ReplayReporterTest, EmptyAndZeroDuration) {
    std::ostringstream out; TradeReporter reporter(out); reporter.report_replay_result(ReplayResult{});
    for(const char* text:{"Acceptance rate: N/A","Cancellation success rate: N/A","Average trade quantity: N/A",
        "Event throughput: N/A","ADD throughput: N/A","CANCEL throughput: N/A","Trade throughput: N/A"}) contains(out.str(),text);
}
TEST(ReplayReporterTest, OverflowAndNoCancels) {
    ReplayResult r{}; r.total_events=r.total_adds=r.accepted_orders=1; r.total_trades=2;
    r.total_traded_volume=std::nullopt; r.elapsed=1s;
    std::ostringstream out; TradeReporter reporter(out); reporter.report_replay_result(r);
    for(const char* text:{"Total traded volume: N/A","Average trade quantity: N/A","Cancellation success rate: N/A","CANCEL throughput: 0 cancels/sec"}) contains(out.str(),text);
}
TEST(ReplayReporterTest, ZeroTradesIsNotUnavailable) {
    ReplayResult r{}; r.total_events=r.total_cancels=r.failed_cancels=1; r.elapsed=1s;
    std::ostringstream out; TradeReporter reporter(out); reporter.report_replay_result(r);
    contains(out.str(),"Trade throughput: 0 trades/sec"); contains(out.str(),"Cancellation success rate: 0%");
}
TEST(ReplayCommandTest, PathsAndCase) {
    for(const auto& path : {std::string("data/replay/Basic.csv"),std::string("C:\\Market Data\\Events.csv")}) {
        const auto r=parse_command("  rEpLaY \""+path+"\"  "); ASSERT_TRUE(r.success);
        EXPECT_EQ(r.command.commandtype,Commandtype::Replay); EXPECT_EQ(r.command.file_path,path);
    }
    const auto r=parse_command("REPLAY data/events.csv"); ASSERT_TRUE(r.success); EXPECT_EQ(r.command.file_path,"data/events.csv");
}
TEST(ReplayCommandTest, MissingAndInvalidQuotes) {
    for(const char* text:{"REPLAY","REPLAY   ","REPLAY \"\"","REPLAY \"file.csv","REPLAY file.csv\"","REPLAY \"one.csv\" extra"}) {
        SCOPED_TRACE(text); EXPECT_FALSE(parse_command(text).success);
    }
}

} // namespace phase4_7


/* PHASE4_CLI_reporting_BEGIN
# Invoked by CTest. Tests the real trading_engine executable through stdin/stdout.
if(NOT DEFINED ENGINE OR NOT DEFINED TEST_DIR)
    message(FATAL_ERROR "ENGINE and TEST_DIR must be provided")
endif()
file(MAKE_DIRECTORY "${TEST_DIR}")

function(run_cli name second_mode out)
    set(input "SELL 1 100 30\nBUY 2 100 5\nBUY 3 101 1\nSIMULATE 1000001\nSIMULATE 1 WRONG\nSIMULATE 1 VERBOSE EXTRA\nHELP\nSIMULATE 1000\nSIMULATE 1000 ${second_mode}\nSIMULATE 0 VERBOSE\nEXIT\n")
    set(path "${TEST_DIR}/${name}.txt")
    file(WRITE "${path}" "${input}")
    execute_process(COMMAND "${ENGINE}" INPUT_FILE "${path}"
        OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr RESULT_VARIABLE rc TIMEOUT 30)
    if(NOT "${rc}" STREQUAL "0")
        message(FATAL_ERROR "${name}: CLI failed (${rc}): ${stderr}")
    endif()
    string(REPLACE "\r\n" "\n" stdout "${stdout}")
    string(REGEX REPLACE "(^|\n)> " "\\1" stdout "${stdout}")
    set(${out} "${stdout}" PARENT_SCOPE)
endfunction()

function(require_text content expected)
    string(FIND "${content}" "${expected}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Missing expected output: ${expected}")
    endif()
endfunction()

function(count_trades content out)
    string(REGEX MATCHALL "TRADE [|] BUY=[0-9]+ [|] SELL=[0-9]+ [|] PRICE=[0-9]+ [|] QTY=[0-9]+" matches "${content}")
    list(LENGTH matches n)
    set(${out} "${n}" PARENT_SCOPE)
endfunction()

function(split_first_summary content before after)
    set(marker "Simulation completed.\n")
    string(FIND "${content}" "${marker}" pos)
    if(pos LESS 0)
        message(FATAL_ERROR "Missing simulation summary")
    endif()
    string(SUBSTRING "${content}" 0 ${pos} prefix)
    string(LENGTH "${marker}" marker_len)
    math(EXPR next "${pos} + ${marker_len}")
    string(SUBSTRING "${content}" ${next} -1 suffix)
    set(${before} "${prefix}" PARENT_SCOPE)
    set(${after} "${suffix}" PARENT_SCOPE)
endfunction()

run_cli(summary SUMMARY baseline)
run_cli(verbose VERBOSE verbose)

foreach(text IN ITEMS baseline verbose)
    require_text("${${text}}" "Order rejected by Engine.")
    require_text("${${text}}" "Order limit exceeded.")
    require_text("${${text}}" "Invalid Reporting mode")
    require_text("${${text}}" "Too many arguments")
    require_text("${${text}}" "SIMULATE <Order_Count> [SUMMARY|VERBOSE]")
    require_text("${${text}}" "Exiting simulator.")
    string(REGEX MATCHALL "Total orders: [0-9]+" totals "${${text}}")
    if(NOT "${totals}" STREQUAL "Total orders: 1000;Total orders: 1000;Total orders: 0")
        message(FATAL_ERROR "${text}: unexpected simulation count/order: ${totals}")
    endif()
endforeach()

count_trades("${baseline}" baseline_count)
if(NOT baseline_count EQUAL 1)
    message(FATAL_ERROR "Summary CLI should print only the manual trade")
endif()

split_first_summary("${verbose}" before_first rest)
split_first_summary("${rest}" before_second rest)
split_first_summary("${rest}" before_third after_third)
count_trades("${before_first}" first_count)
count_trades("${before_second}" second_count)
count_trades("${before_third}${after_third}" zero_count)
if(NOT first_count EQUAL 1 OR NOT zero_count EQUAL 0)
    message(FATAL_ERROR "Default summary or zero-order verbose run printed unexpected trades")
endif()
require_text("${before_first}" "TRADE | BUY=2 | SELL=1 | PRICE=100 | QTY=5")

# The second summary is immediately after its trade lines.
string(REGEX MATCH "Total trades: ([0-9]+)" second_total "${before_third}")
if(NOT second_total)
    message(FATAL_ERROR "Missing second simulation trade total")
endif()
set(expected_count "${CMAKE_MATCH_1}")
if(expected_count LESS 1 OR NOT second_count EQUAL expected_count)
    message(FATAL_ERROR "Verbose trade lines (${second_count}) differ from new trades (${expected_count})")
endif()
require_text("${after_third}" "Total orders: 0\nAccepted orders: 0\nRejected orders: 0\nTotal trades: 0")

# No prior manual trade should reappear in the verbose simulation.
string(FIND "${before_second}" "TRADE | BUY=2 | SELL=1 | PRICE=100 | QTY=5" repeated)
if(NOT repeated EQUAL -1)
    message(FATAL_ERROR "Verbose mode replayed an earlier manual trade")
endif()

# Same seed and inputs: changing reporting mode must not change other CLI output.
foreach(text IN ITEMS baseline verbose)
    string(REGEX REPLACE "TRADE [|] BUY=[0-9]+ [|] SELL=[0-9]+ [|] PRICE=[0-9]+ [|] QTY=[0-9]+\n" "" clean_${text} "${${text}}")
endforeach()
# Wall-clock measurements vary between independent executions.
foreach(text IN ITEMS baseline verbose)
    string(REGEX REPLACE "(Execution time|Order throughput|Trade throughput):[^\n]*\n" "" clean_${text} "${clean_${text}}")
endforeach()
if(NOT "${clean_baseline}" STREQUAL "${clean_verbose}")
    message(FATAL_ERROR "Summary and verbose CLI output differ beyond trade lines")
endif()
message(STATUS "Reporting CLI end-to-end checks passed")
PHASE4_CLI_reporting_END */


/* PHASE4_CLI_book_BEGIN
# End-to-end test: run the actual simulator through stdin/stdout.
if(NOT DEFINED ENGINE OR NOT DEFINED TEST_DIR)
    message(FATAL_ERROR "ENGINE and TEST_DIR must be provided")
endif()
file(MAKE_DIRECTORY "${TEST_DIR}")

function(run_cli name input result)
    set(path "${TEST_DIR}/${name}.txt")
    file(WRITE "${path}" "${input}")
    execute_process(COMMAND "${ENGINE}" INPUT_FILE "${path}"
        OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr RESULT_VARIABLE rc TIMEOUT 25)
    if(NOT "${rc}" STREQUAL "0")
        message(FATAL_ERROR "${name}: executable failed (${rc})\n${stderr}\n${stdout}")
    endif()
    string(REPLACE "\r\n" "\n" stdout "${stdout}")
    set(${result} "${stdout}" PARENT_SCOPE)
endfunction()

function(require_text content expected)
    string(FIND "${content}" "${expected}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Missing expected output: ${expected}\nActual output:\n${content}")
    endif()
endfunction()

function(require_count content pattern expected)
    string(REGEX MATCHALL "${pattern}" matches "${content}")
    list(LENGTH matches count)
    if(NOT count EQUAL expected)
        message(FATAL_ERROR "Expected ${expected} matches for ${pattern}, got ${count}\n${content}")
    endif()
endfunction()

# Count numeric depth rows, regardless of padding or which side is missing.
function(require_rows content expected)
    string(REGEX MATCHALL "(^|\n)[ ]*[0-9]+[ ]+[0-9]+[ ]+[0-9]+[ ]*[|][^\n]*|(^|\n)[ ]*[|][ ]*[0-9]+[ ]+[0-9]+[ ]+[0-9]+[ ]*" rows "${content}")
    list(LENGTH rows count)
    if(NOT count EQUAL expected)
        message(FATAL_ERROR "Expected ${expected} depth rows, got ${count}\n${content}")
    endif()
endfunction()

# 1. Empty book, help, one-sided and refreshed top-of-book state.
run_cli(state "HELP\nBEST\nBOOK\nBUY 1 100 40\nBEST\nBUY 2 100 60\nBUY 3 95 200\nSELL 4 105 30\nSELL 5 105 70\nSELL 6 110 150\nBEST\nCANCEL 1\nBEST\nEXIT\n" output)
require_text("${output}" "BOOK [Depth]")
require_text("${output}" "BEST")
require_text("${output}" "Best Bid: N/A")
require_text("${output}" "Best Ask: N/A")
require_text("${output}" "Spread: N/A")
require_text("${output}" "Mid-Price: N/A")
require_text("${output}" "Best Bid: 100 | Qty: 40 | Orders: 1")
require_text("${output}" "Best Bid: 100 | Qty: 100 | Orders: 2")
require_text("${output}" "Best Ask: 105 | Qty: 100 | Orders: 2")
require_text("${output}" "Best Bid: 100 | Qty: 60 | Orders: 1")
require_text("${output}" "Spread: 5")
require_text("${output}" "Mid-Price: 102.5")
require_text("${output}" "Exiting simulator.")
require_rows("${output}" 0)

# 2. Depth and boundary behaviour. Six occupied bid levels and two asks.
set(seed "BUY 1 100 40\nBUY 2 100 60\nBUY 3 95 200\nBUY 4 90 50\nBUY 5 85 20\nBUY 6 80 10\nBUY 7 75 5\nSELL 8 105 30\nSELL 9 110 70\n")
run_cli(default "${seed}BOOK\nEXIT\n" output)
require_rows("${output}" 5)
require_text("${output}" "Best Bid: 100")
require_text("${output}" "Best Ask: 105")
run_cli(one "${seed}bOoK 1\nEXIT\n" output)
require_rows("${output}" 1)
run_cli(two "${seed}BOOK 2\nEXIT\n" output)
require_rows("${output}" 2)
run_cli(max "${seed}BOOK 100\nEXIT\n" output)
require_rows("${output}" 6)
run_cli(invalid "${seed}BOOK 0\nBOOK -5\nBOOK ABC\nBOOK 1 EXTRA\nBEST 1\nBOOK 101\nBEST\nEXIT\n" output)
require_text("${output}" "Book depth limit exceeded.")
require_count("${output}" "ORDER BOOK" 0)
require_count("${output}" "TOP OF BOOK" 1)
require_rows("${output}" 0)
require_text("${output}" "Best Bid: 100 | Qty: 100 | Orders: 2")

# 3. A snapshot error must not terminate the REPL or mutate the book.
run_cli(overflow "BUY 1 100 18446744073709551615\nBUY 2 100 1\nBEST\nBOOK\nCANCEL 2\nBEST\nEXIT\n" output)
require_count("${output}" "Order book quantity overflow" 2)
require_text("${output}" "Order cancelled successfully.")
require_text("${output}" "Best Bid: 100 | Qty: 18446744073709551615 | Orders: 1")
require_text("${output}" "Exiting simulator.")

# 4. Inserting BOOK/BEST commands must not change actual execution.
set(orders "SELL 1 105 30\nSELL 2 105 70\n")
set(fill "BUY 3 105 50\nBEST\nEXIT\n")
run_cli(baseline "${orders}${fill}" baseline)
run_cli(observed "${orders}BOOK\nBEST\n${fill}" observed)
foreach(name IN ITEMS baseline observed)
    string(REGEX MATCHALL "TRADE [|] BUY=[0-9]+ [|] SELL=[0-9]+ [|] PRICE=[0-9]+ [|] QTY=[0-9]+" trades_${name} "${${name}}")
    require_text("${${name}}" "Best Ask: 105 | Qty: 50 | Orders: 1")
endforeach()
set(expected "TRADE | BUY=3 | SELL=1 | PRICE=105 | QTY=30;TRADE | BUY=3 | SELL=2 | PRICE=105 | QTY=20")
if(NOT "${trades_baseline}" STREQUAL "${expected}" OR NOT "${trades_observed}" STREQUAL "${expected}")
    message(FATAL_ERROR "FIFO execution differed: baseline=${trades_baseline}; observed=${trades_observed}")
endif()
message(STATUS "BOOK/BEST CLI checks passed")
PHASE4_CLI_book_END */


/* PHASE4_CLI_replay_BEGIN
# Runs the real CLI with isolated input files; never asserts wall-clock speeds.
if(NOT DEFINED ENGINE OR NOT DEFINED TEST_DIR OR NOT DEFINED DATA_DIR)
    message(FATAL_ERROR "ENGINE, TEST_DIR and DATA_DIR are required")
endif()
file(MAKE_DIRECTORY "${TEST_DIR}")
function(run_cli name input out)
    file(WRITE "${TEST_DIR}/${name}.txt" "${input}")
    execute_process(COMMAND "${ENGINE}" INPUT_FILE "${TEST_DIR}/${name}.txt"
        WORKING_DIRECTORY "${DATA_DIR}"
        OUTPUT_VARIABLE stdout ERROR_VARIABLE stderr RESULT_VARIABLE rc TIMEOUT 30)
    if(NOT "${rc}" STREQUAL "0")
        message(FATAL_ERROR "${name}: CLI failed (${rc})\n${stdout}\n${stderr}")
    endif()
    string(REPLACE "\r\n" "\n" stdout "${stdout}")
    string(REPLACE "\r\n" "\n" stderr "${stderr}")
    set(${out} "${stdout}\n${stderr}" PARENT_SCOPE)
endfunction()
function(require_text content expected)
    string(FIND "${content}" "${expected}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "Missing: ${expected}\nActual:\n${content}")
    endif()
endfunction()
function(reject_text content unexpected)
    string(FIND "${content}" "${unexpected}" pos)
    if(NOT pos EQUAL -1)
        message(FATAL_ERROR "Unexpected: ${unexpected}\nActual:\n${content}")
    endif()
endfunction()
run_cli(basic "HELP\nREPLAY basic_matching.csv\nBEST\nCANCEL 104\nBEST\nEXIT\n" output)
foreach(expected IN ITEMS "REPLAY <CSV_FILE_PATH>" "Events loaded: 6" "Replay completed."
    "Total ADD events: 4" "Total CANCEL events: 2" "Accepted orders: 4" "Rejected orders: 0"
    "Successful cancellations: 1" "Failed cancellations: 1" "Total trades: 2" "Total traded volume: 30"
    "Average trade quantity: 15" "CSV parsing time:" "Replay execution time:" "Combined duration:"
    "Best Bid: 105 | Qty: 5 | Orders: 1" "Best Bid: N/A" "Best Ask: N/A" "Exiting simulator.")
    require_text("${output}" "${expected}")
endforeach()
reject_text("${output}" "Replay failed:")

# FIFO and price priority are asserted with exact trade IDs in the C++ tests.
run_cli(fifo "REPLAY fifo_matching.csv\nBEST\nEXIT\n" output)
require_text("${output}" "Total trades: 3")
require_text("${output}" "Total traded volume: 60")
require_text("${output}" "Best Ask: 100 | Qty: 30 | Orders: 1")
run_cli(multilevel "REPLAY multi_level_matching.csv\nBEST\nEXIT\n" output)
require_text("${output}" "Total trades: 3")
require_text("${output}" "Total traded volume: 70")
require_text("${output}" "Best Ask: 110 | Qty: 20 | Orders: 1")
run_cli(rejected "REPLAY rejected_events.csv\nBEST\nEXIT\n" output)
foreach(expected IN ITEMS "Total events: 7" "Accepted orders: 1" "Rejected orders: 3"
    "Successful cancellations: 1" "Failed cancellations: 2" "Total trades: 0")
    require_text("${output}" "${expected}")
endforeach()
reject_text("${output}" "Replay failed:")

# Preload an order, attempt a dataset whose valid first record must never reach the engine.
foreach(name IN ITEMS invalid_sequence invalid_timestamp malformed_event)
    run_cli("${name}" "BUY 99 95 10\nREPLAY ${name}.csv\nBEST\nCANCEL 99\nBEST\nEXIT\n" output)
    require_text("${output}" "Replay failed: CSV error at line 3:")
    require_text("${output}" "Best Bid: 95 | Qty: 10 | Orders: 1")
    require_text("${output}" "Best Bid: N/A")
    reject_text("${output}" "Replay completed.")
    reject_text("${output}" "Warning: Engine state may have changed.")
endforeach()
# Quoted paths with spaces, and a missing file must not terminate the REPL.
file(MAKE_DIRECTORY "${TEST_DIR}/with spaces")
file(COPY "${DATA_DIR}/basic_matching.csv" DESTINATION "${TEST_DIR}/with spaces")
run_cli(quoted "REPLAY \"${TEST_DIR}/with spaces/basic_matching.csv\"\nEXIT\n" output)
require_text("${output}" "Total traded volume: 30")
run_cli(missing "REPLAY \"${TEST_DIR}/file-that-does-not-exist.csv\"\nBUY 8 100 2\nBEST\nEXIT\n" output)
require_text("${output}" "Replay failed:")
require_text("${output}" "Best Bid: 100 | Qty: 2 | Orders: 1")
reject_text("${output}" "Replay completed.")
message(STATUS "Replay CLI checks passed")
PHASE4_CLI_replay_END */
