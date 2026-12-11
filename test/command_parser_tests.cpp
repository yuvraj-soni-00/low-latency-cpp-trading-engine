#include "simulator/command_parser.hpp"

#include <gtest/gtest.h>

using namespace trading;
using namespace trading::simulator;

// ---------------- BUY COMMAND TESTS ----------------

TEST(CommandParserTests, ParsesBuyOrder) {
    Parseresult result = parse_command("BUY 101 100 50");

    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.command.commandtype, Commandtype::PlaceOrder);

    EXPECT_EQ(result.command.order.orderid, 101);
    EXPECT_EQ(result.command.order.price, 100);
    EXPECT_EQ(result.command.order.quantity, 50);
    EXPECT_EQ(result.command.order.side, Side::Buy);
}

TEST(CommandParserTests, ParsesSellOrder) {
    Parseresult result = parse_command("SELL 102 105 30");

    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.command.commandtype, Commandtype::PlaceOrder);

    EXPECT_EQ(result.command.order.orderid, 102);
    EXPECT_EQ(result.command.order.price, 105);
    EXPECT_EQ(result.command.order.quantity, 30);
    EXPECT_EQ(result.command.order.side, Side::Sell);
}

TEST(CommandParserTests, SupportsLowercaseCommands) {
    Parseresult result = parse_command("buy 101 100 50");

    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.command.order.side, Side::Buy);
}

TEST(CommandParserTests, SupportsExtraWhitespace) {
    Parseresult result = parse_command("   BUY    101   100   50   ");

    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.command.order.orderid, 101);
}

// ---------------- CANCEL COMMAND TESTS ----------------

TEST(CommandParserTests, ParsesCancelCommand) {
    Parseresult result = parse_command("CANCEL 101");

    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.command.commandtype, Commandtype::CancelOrder);
    EXPECT_EQ(result.command.orderId, 101);
}

TEST(CommandParserTests, RejectsCancelWithoutId) {
    Parseresult result = parse_command("CANCEL");

    EXPECT_FALSE(result.success);
    EXPECT_FALSE(result.error.empty());
}

TEST(CommandParserTests, RejectsCancelWithExtraArguments) {
    Parseresult result = parse_command("CANCEL 101 200");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsInvalidCancelId) {
    Parseresult result = parse_command("CANCEL ABC");

    EXPECT_FALSE(result.success);
}

// ---------------- HELP AND EXIT TESTS ----------------

TEST(CommandParserTests, ParsesHelpCommand) {
    Parseresult result = parse_command("HELP");

    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.command.commandtype, Commandtype::Help);
}

TEST(CommandParserTests, ParsesExitCommand) {
    Parseresult result = parse_command("EXIT");

    ASSERT_TRUE(result.success);
    EXPECT_EQ(result.command.commandtype, Commandtype::Exit);
}

TEST(CommandParserTests, RejectsHelpWithArguments) {
    Parseresult result = parse_command("HELP 123");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsExitWithArguments) {
    Parseresult result = parse_command("EXIT 123");

    EXPECT_FALSE(result.success);
}

// ---------------- INVALID INPUT TESTS ----------------

TEST(CommandParserTests, RejectsEmptyInput) {
    Parseresult result = parse_command("");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsWhitespaceOnlyInput) {
    Parseresult result = parse_command("      ");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsUnknownCommand) {
    Parseresult result = parse_command("HOLD 101 100 50");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsMissingOrderFields) {
    Parseresult result = parse_command("BUY 101 100");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsExtraOrderArguments) {
    Parseresult result = parse_command("BUY 101 100 50 999");

    EXPECT_FALSE(result.success);
}

// ---------------- INTEGER CONVERSION TESTS ----------------

TEST(CommandParserTests, RejectsNonNumericOrderId) {
    Parseresult result = parse_command("BUY ABC 100 50");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsNonNumericPrice) {
    Parseresult result = parse_command("BUY 101 ABC 50");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsNonNumericQuantity) {
    Parseresult result = parse_command("BUY 101 100 ABC");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsNegativeOrderId) {
    Parseresult result = parse_command("BUY -101 100 50");

    EXPECT_FALSE(result.success);
}

// ---------------- OVERFLOW TESTS ----------------

TEST(CommandParserTests, RejectsOrderIdOverflow) {
    Parseresult result =
        parse_command("BUY 18446744073709551616 100 50");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsPriceOverflow) {
    Parseresult result =
        parse_command("BUY 101 9223372036854775808 50");

    EXPECT_FALSE(result.success);
}

TEST(CommandParserTests, RejectsQuantityOverflow) {
    Parseresult result =
        parse_command("BUY 101 100 18446744073709551616");

    EXPECT_FALSE(result.success);
}

// ---------------- PARSER VS ENGINE VALIDATION ----------------

TEST(CommandParserTests, DoesNotValidateTradingRules) {
    Parseresult result = parse_command("BUY 101 -100 0");

    ASSERT_TRUE(result.success);

    EXPECT_EQ(result.command.order.price, -100);
    EXPECT_EQ(result.command.order.quantity, 0);
}