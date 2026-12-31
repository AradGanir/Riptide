// Checks that the exchange sends each private message only to the trader it is about.

#include <gtest/gtest.h>

#include <optional>
#include <variant>
#include <vector>

#include "riptide/exchange.h"

// ---------------------------------------------------------------- helpers

static void place(Exchange& exchange, TraderNumber trader, ClientOrderId id, Side side, Price price, Quantity qty) {
    OrderRequest request{id, side, OrderType::Limit, price, qty};
    exchange.requestPlaceOrder(request, trader);
    exchange.processNextAction();
}

// Empties the inbox and returns only its private messages.
static std::vector<PrivateMessage> takePrivate(Inbox& inbox) {
    std::vector<PrivateMessage> result;
    for (const Message& message : inbox) {
        if (const auto* m = std::get_if<PrivateMessage>(&message)) result.push_back(*m);
    }
    inbox.clear();
    return result;
}

static void expectFilled(const PrivateMessage& message, ClientOrderId id, Side side, Quantity qty, Liquidity liquidity) {
    const auto* fill = std::get_if<OrderFilled>(&message);
    ASSERT_NE(fill, nullptr);
    EXPECT_EQ(fill->orderId, id);
    EXPECT_EQ(fill->side, side);
    EXPECT_EQ(fill->price, 100);
    EXPECT_EQ(fill->quantity, qty);
    EXPECT_EQ(fill->liquidity, liquidity);
}

static void expectRejected(const PrivateMessage& message, ActionType action, ClientOrderId id, OrderError reason) {
    const auto* reject = std::get_if<ActionRejected>(&message);
    ASSERT_NE(reject, nullptr);
    EXPECT_EQ(reject->actionType, action);
    EXPECT_EQ(reject->orderId, id);
    EXPECT_EQ(reject->reason, reason);
}

// ---------------------------------------------------------------- tests

TEST(Exchange, OwnersGetOnlyTheirOwnMessages) {
    Exchange exchange;
    Inbox makerInbox, takerInbox;
    const TraderNumber maker = exchange.registerTrader(makerInbox);
    const TraderNumber taker = exchange.registerTrader(takerInbox);

    // The taker also has an order 1, so the client number alone can't pick the right owner.
    place(exchange, maker, 7, Side::Sell, 100, 10);
    place(exchange, taker, 1, Side::Buy, 90, 5);
    place(exchange, maker, 1, Side::Sell, 110, 5);
    auto toMaker = takePrivate(makerInbox);
    auto toTaker = takePrivate(takerInbox);
    ASSERT_EQ(toMaker.size(), 2u);
    ASSERT_EQ(toTaker.size(), 1u);
    EXPECT_EQ(std::get<OrderAccepted>(toMaker[0]).id, 7u);
    EXPECT_EQ(std::get<OrderAccepted>(toMaker[1]).side, Side::Sell);
    EXPECT_EQ(std::get<OrderAccepted>(toTaker[0]).side, Side::Buy);

    place(exchange, taker, 2, Side::Buy, 100, 4);
    toMaker = takePrivate(makerInbox);
    toTaker = takePrivate(takerInbox);
    ASSERT_EQ(toMaker.size(), 1u);
    expectFilled(toMaker[0], 7, Side::Sell, 4, Liquidity::Maker);
    ASSERT_EQ(toTaker.size(), 2u);
    EXPECT_EQ(std::get<OrderAccepted>(toTaker[0]).id, 2u);
    expectFilled(toTaker[1], 2, Side::Buy, 4, Liquidity::Taker);

    exchange.requestCancelOrder(1, taker);  // must leave the maker's order 1 alone
    exchange.processNextAction();
    toTaker = takePrivate(takerInbox);
    ASSERT_EQ(toTaker.size(), 1u);
    EXPECT_EQ(std::get<OrderCancelled>(toTaker[0]).quantity, 5u);
    EXPECT_TRUE(takePrivate(makerInbox).empty());
}

TEST(Exchange, OnlyTheSenderHearsAboutAReject) {
    Exchange exchange;
    Inbox senderInbox, otherInbox;
    const TraderNumber sender = exchange.registerTrader(senderInbox);
    const TraderNumber other = exchange.registerTrader(otherInbox);
    place(exchange, other, 1, Side::Sell, 100, 10);
    takePrivate(otherInbox);

    place(exchange, sender, 5, Side::Buy, 100, 0);  // turned down by the book
    exchange.requestCancelOrder(1, sender);         // the other trader's number
    exchange.requestModifyOrder(1, 100, 5, sender);
    while (exchange.processNextAction()) {}

    const auto rejects = takePrivate(senderInbox);
    ASSERT_EQ(rejects.size(), 3u);
    expectRejected(rejects[0], ActionType::New, 5, OrderError::QuantityInvalid);
    expectRejected(rejects[1], ActionType::Cancel, 1, OrderError::IdNotFound);
    expectRejected(rejects[2], ActionType::Modify, 1, OrderError::IdNotFound);
    EXPECT_TRUE(takePrivate(otherInbox).empty());
}
