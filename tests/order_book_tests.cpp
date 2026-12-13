//
// Created by Arad Ganir on 12/11/26.
//

#include <cstdio>

#include <gtest/gtest.h>
#include "../order_book.h"
#include <limits>

// Market orders use an extreme price so the normal crossing check works.
// Change this if you picked a different convention.
static Order market(OrderId id, Side side, Quantity qty) {
    Price p = (side == Side::Buy) ? std::numeric_limits<Price>::max()
                                  : std::numeric_limits<Price>::min();
    return Order{id, side, OrderType::Market, p, qty, qty};
}

// Checks one trade: who bought, who sold, at what price, how much.
static void expectTrade(const Trade& t, OrderId bidId, OrderId askId,
                        Price price, Quantity qty) {
    EXPECT_EQ(t.GetBidTrade().orderId, bidId);
    EXPECT_EQ(t.GetAskTrade().orderId, askId);
    EXPECT_EQ(t.GetBidTrade().price, price);
    EXPECT_EQ(t.GetAskTrade().price, price);   // your rule: both sides agree
    EXPECT_EQ(t.GetBidTrade().quantity, qty);
    EXPECT_EQ(t.GetAskTrade().quantity, qty);
}

static Order limit(OrderId id, Side side, Price price, Quantity qty) {
    return Order{id, side, OrderType::Limit, price, qty, qty};
}

TEST(OrderBookResting, EmptyBookHasNoBestPrices) {
    OrderBook book;
    EXPECT_FALSE(book.getBestBid().has_value());
    EXPECT_FALSE(book.getBestAsk().has_value());
}

TEST(OrderBookResting, BestBidHighestBestAskIsLowest) {
    OrderBook book;
    Order b1 = limit(1, Side::Buy, 90, 10);
    Order b2 = limit(2, Side::Buy, 100, 10);
    Order a1 = limit(3,Side::Sell, 102, 10);
    Order a2 = limit(4,Side::Sell, 101, 10);

    book.addOrder(b1);
    book.addOrder(b2);
    book.addOrder(a1);
    book.addOrder(a2);

    EXPECT_EQ(book.getBestBid(), 100);
    EXPECT_EQ(book.getBestAsk(), 101);
}

TEST(OrderBookCancel, UnknownIdReturnsFalse) {
    OrderBook book;
    EXPECT_FALSE(book.cancelOrder(42));
}

TEST(OrderBookCancel, CancelOneOfSeveralKeepsLevel) {
    OrderBook book;
    Order a1 = limit(1, Side::Sell, 101, 10);
    Order a2 = limit(2, Side::Sell, 101, 10);
    Order a3 = limit(3, Side::Sell, 101, 10);
    book.addOrder(a1); book.addOrder(a2); book.addOrder(a3);

    EXPECT_TRUE(book.cancelOrder(2));          // middle of the queue
    EXPECT_EQ(book.getBestAsk(), 101);         // level still there
    EXPECT_TRUE(book.cancelOrder(1));
    EXPECT_TRUE(book.cancelOrder(3));
    EXPECT_FALSE(book.getBestAsk().has_value());  // level gone
}

TEST(OrderBookMatching, NoCrossMeansNoTrade) {
    OrderBook book;
    Order a = limit(1, Side::Sell, 100, 10);
    Order b = limit(2, Side::Buy, 99, 10);
    book.addOrder(a);
    Trades trades = book.addOrder(b).value;

    EXPECT_TRUE(trades.empty());
    EXPECT_EQ(book.getBestBid(), 99);
    EXPECT_EQ(book.getBestAsk(), 100);
}

TEST(OrderBookMatching, ExactFillEmptiesBook) {
    OrderBook book;
    Order a = limit(1, Side::Sell, 100, 10);
    Order b = limit(2, Side::Buy, 100, 10);
    book.addOrder(a);
    Trades trades = book.addOrder(b).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 2, 1, 100, 10);
    EXPECT_FALSE(book.getBestBid().has_value());
    EXPECT_FALSE(book.getBestAsk().has_value());
    EXPECT_FALSE(book.cancelOrder(1));   // filled orders are gone
    EXPECT_FALSE(book.cancelOrder(2));
}

TEST(OrderBookMatching, FillsAtRestingPrice) {
    OrderBook book;
    Order a = limit(1, Side::Sell, 100, 10);
    Order b = limit(2, Side::Buy, 105, 10);   // willing to pay more
    book.addOrder(a);
    Trades trades = book.addOrder(b).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 2, 1, 100, 10);    // trades at the ask, not 105
}

TEST(OrderBookMatching, IncomingSellFillsAtRestingBid) {
    OrderBook book;
    Order b = limit(1, Side::Buy, 100, 10);
    Order a = limit(2, Side::Sell, 95, 10);
    book.addOrder(b);
    Trades trades = book.addOrder(a).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 1, 2, 100, 10);
}

TEST(OrderBookMatching, PartialFillOfIncomingRestsLeftover) {
    OrderBook book;
    Order a = limit(1, Side::Sell, 100, 10);
    Order b = limit(2, Side::Buy, 100, 15);
    book.addOrder(a);
    Trades trades = book.addOrder(b).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 2, 1, 100, 10);
    EXPECT_FALSE(book.getBestAsk().has_value());
    EXPECT_EQ(book.getBestBid(), 100);        // 5 left, resting

    // Prove exactly 5 rested: a sell of 5 clears it.
    Order a2 = limit(3, Side::Sell, 100, 5);
    trades = book.addOrder(a2).value;
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 2, 3, 100, 5);
    EXPECT_FALSE(book.getBestBid().has_value());
}

TEST(OrderBookMatching, PartialFillOfRestingOrderKeepsIt) {
    OrderBook book;
    Order a = limit(1, Side::Sell, 100, 10);
    Order b1 = limit(2, Side::Buy, 100, 4);
    Order b2 = limit(3, Side::Buy, 100, 6);
    book.addOrder(a);

    Trades trades = book.addOrder(b1).value;
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 2, 1, 100, 4);
    EXPECT_EQ(book.getBestAsk(), 100);        // 6 left on the ask

    trades = book.addOrder(b2).value;
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 3, 1, 100, 6);
    EXPECT_FALSE(book.getBestAsk().has_value());
}

TEST(OrderBookMatching, TimePriorityWithinLevel) {
    OrderBook book;
    Order a1 = limit(1, Side::Sell, 100, 10);   // arrived first
    Order a2 = limit(2, Side::Sell, 100, 10);
    Order b = limit(3, Side::Buy, 100, 10);
    book.addOrder(a1);
    book.addOrder(a2);
    Trades trades = book.addOrder(b).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 3, 1, 100, 10);    // first in, first filled
    EXPECT_FALSE(book.cancelOrder(1));        // gone
    EXPECT_TRUE(book.cancelOrder(2));         // still resting
}

TEST(OrderBookMatching, WalksMultipleLevels) {
    OrderBook book;
    Order a1 = limit(1, Side::Sell, 100, 10);
    Order a2 = limit(2, Side::Sell, 101, 10);
    Order b = limit(3, Side::Buy, 101, 15);
    book.addOrder(a1);
    book.addOrder(a2);
    Trades trades = book.addOrder(b).value;

    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 3, 1, 100, 10);    // best price first
    expectTrade(trades[1], 3, 2, 101, 5);
    EXPECT_EQ(book.getBestAsk(), 101);        // 5 left at 101
    EXPECT_FALSE(book.getBestBid().has_value());
}

TEST(OrderBookMatching, StopsAtLimitPrice) {
    OrderBook book;
    Order a1 = limit(1, Side::Sell, 100, 10);
    Order a2 = limit(2, Side::Sell, 102, 10);
    Order b = limit(3, Side::Buy, 101, 15);
    book.addOrder(a1);
    book.addOrder(a2);
    Trades trades = book.addOrder(b).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 3, 1, 100, 10);
    EXPECT_EQ(book.getBestBid(), 101);        // 5 rests at its limit
    EXPECT_EQ(book.getBestAsk(), 102);        // untouched
}

TEST(OrderBookMatching, MarketOrderWalksAndNeverRests) {
    OrderBook book;
    Order a1 = limit(1, Side::Sell, 100, 10);
    Order a2 = limit(2, Side::Sell, 105, 10);
    Order m = market(3, Side::Buy, 25);       // more than the book has
    book.addOrder(a1);
    book.addOrder(a2);
    Trades trades = book.addOrder(m).value;

    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 3, 1, 100, 10);
    expectTrade(trades[1], 3, 2, 105, 10);
    EXPECT_FALSE(book.getBestAsk().has_value());
    EXPECT_FALSE(book.getBestBid().has_value());   // leftover 5 dropped
    EXPECT_FALSE(book.cancelOrder(3));
}

TEST(OrderBookMatching, MarketOrderOnEmptyBookDoesNothing) {
    OrderBook book;
    Order m = market(1, Side::Sell, 10);
    Trades trades = book.addOrder(m).value;

    EXPECT_TRUE(trades.empty());
    EXPECT_FALSE(book.getBestBid().has_value());
    EXPECT_FALSE(book.getBestAsk().has_value());
}

TEST(OrderBookMatching, MarketBuyIgnoresPrice) {
    OrderBook book;
    // Price = 0 against resting sell, got no trades. Trades should have a list
    Order l1 = limit(1, Side::Sell, 100, 10);
    Order m{2, Side::Buy,  OrderType::Market, 0, 10, 10};
    book.addOrder(l1);
    Trades trades = book.addOrder(m).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0],2, 1, 100, 10);
    EXPECT_FALSE(book.getBestAsk().has_value());
}

TEST(OrderBookMatching, MarketSellIgnoresPrice) {
    OrderBook book;
    Order b = limit(1, Side::Buy, 100, 10);
    Order m{2, Side::Sell, OrderType::Market, 999, 10, 10};
    book.addOrder(b);
    Trades trades = book.addOrder(m).value;

    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 1, 2, 100, 10);    // fills at the resting bid
    EXPECT_FALSE(book.getBestBid().has_value());
}

TEST(OrderBookAdd, DuplicateIdIsRejected) {
    OrderBook book;
    Order first = limit(1, Side::Sell, 100, 10);
    Order duplicate = limit(1, Side::Sell, 90, 5);

    EXPECT_TRUE(book.addOrder(first).ok());
    OrderResult<Trades> result = book.addOrder(duplicate);

    EXPECT_FALSE(result.ok());
    EXPECT_TRUE(result.value.empty());
    EXPECT_EQ(book.getBestAsk(), 100);   // original untouched, 90 never rested
}