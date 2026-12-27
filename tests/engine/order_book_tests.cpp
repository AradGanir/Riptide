//
// Created by Arad Ganir on 12/11/26.
//

#include <gtest/gtest.h>

#include <optional>

#include "../../src/order_book.h"

// ---------------------------------------------------------------- helpers

static Order limit(OrderId id, Side side, Price price, Quantity qty) {
    return Order{id, side, OrderType::Limit, price, qty, qty};
}

// The book must ignore a market order's price, so tests can pass a silly one.
static Order market(OrderId id, Side side, Quantity qty, Price price = 0) {
    return Order{id, side, OrderType::Market, price, qty, qty};
}

// Adds an order that must be accepted, and returns its trades.
static Trades add(OrderBook& book, Order order) {
    OrderResult<Trades> result = book.addOrder(order);
    EXPECT_TRUE(result.ok()) << "order " << order.id << " was rejected";
    return result.value;
}

// Adds an order that must be rejected for this reason, without trading.
static void expectRejected(OrderBook& book, Order order, OrderError reason) {
    OrderResult<Trades> result = book.addOrder(order);
    EXPECT_EQ(result.Error, reason) << "order " << order.id;
    EXPECT_TRUE(result.value.empty()) << "order " << order.id;
}

// Checks one trade: who bought, who sold, at what price, how much.
static void expectTrade(const Trade& t, OrderId bidId, OrderId askId, Price price, Quantity qty) {
    EXPECT_EQ(t.GetBidTrade().orderId, bidId);
    EXPECT_EQ(t.GetAskTrade().orderId, askId);
    EXPECT_EQ(t.GetBidTrade().price, price);
    EXPECT_EQ(t.GetAskTrade().price, price);
    EXPECT_EQ(t.GetBidTrade().quantity, qty);
    EXPECT_EQ(t.GetAskTrade().quantity, qty);
}

// Checks the best prices. std::nullopt means that side is empty.
static void expectBest(const OrderBook& book, std::optional<Price> bid, std::optional<Price> ask) {
    EXPECT_EQ(book.getBestBid(), bid);
    EXPECT_EQ(book.getBestAsk(), ask);
}

// ---------------------------------------------------------------- resting and cancelling

TEST(OrderBook, RestingOrdersSetBestPrices) {
    OrderBook book;
    expectBest(book, std::nullopt, std::nullopt);

    // Each side gets a worse, a better, then a middle price. Nothing crosses.
    EXPECT_TRUE(add(book, limit(1, Side::Buy, 90, 10)).empty());
    EXPECT_TRUE(add(book, limit(2, Side::Buy, 100, 10)).empty());
    EXPECT_TRUE(add(book, limit(3, Side::Buy, 95, 10)).empty());
    EXPECT_TRUE(add(book, limit(4, Side::Sell, 110, 10)).empty());
    EXPECT_TRUE(add(book, limit(5, Side::Sell, 101, 10)).empty());
    EXPECT_TRUE(add(book, limit(6, Side::Sell, 105, 10)).empty());
    expectBest(book, 100, 101);
}

TEST(OrderBook, CancelRemovesOrderThenEmptyLevel) {
    for (Side side : {Side::Buy, Side::Sell}) {
        SCOPED_TRACE(side == Side::Buy ? "bids" : "asks");
        OrderBook book;
        const auto best = [&] { return side == Side::Buy ? book.getBestBid() : book.getBestAsk(); };
        for (OrderId id : {1, 2, 3}) add(book, limit(id, side, 100, 10));

        EXPECT_TRUE(book.cancelOrder(2).ok());  // middle of the queue
        EXPECT_TRUE(book.cancelOrder(1).ok());  // front
        EXPECT_EQ(best(), 100);                 // order 3 keeps the level alive
        EXPECT_TRUE(book.cancelOrder(3).ok());
        EXPECT_EQ(best(), std::nullopt);

        EXPECT_EQ(book.cancelOrder(3).Error, OrderError::IdNotFound);   // already cancelled
        EXPECT_EQ(book.cancelOrder(42).Error, OrderError::IdNotFound);  // never existed
    }
}

// ---------------------------------------------------------------- limit order matching

TEST(OrderBook, ExactFillTradesAtRestingPriceAndEmptiesBook) {
    OrderBook book;

    add(book, limit(1, Side::Sell, 100, 10));
    Trades trades = add(book, limit(2, Side::Buy, 105, 10));  // willing to pay more
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 2, 1, 100, 10);
    expectBest(book, std::nullopt, std::nullopt);

    add(book, limit(3, Side::Buy, 100, 10));
    trades = add(book, limit(4, Side::Sell, 95, 10));  // willing to take less
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 3, 4, 100, 10);
    expectBest(book, std::nullopt, std::nullopt);

    for (OrderId id : {1, 2, 3, 4}) {
        EXPECT_EQ(book.cancelOrder(id).Error, OrderError::IdNotFound) << "order " << id;
    }
}

TEST(OrderBook, FillsOldestFirstAndPartialFillKeepsItsPlace) {
    OrderBook book;
    add(book, limit(1, Side::Sell, 100, 10));
    add(book, limit(2, Side::Sell, 100, 10));

    Trades trades = add(book, limit(3, Side::Buy, 100, 4));
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 3, 1, 100, 4);

    // Order 1 has 6 left and is still ahead of order 2.
    trades = add(book, limit(4, Side::Buy, 100, 9));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 4, 1, 100, 6);
    expectTrade(trades[1], 4, 2, 100, 3);

    EXPECT_EQ(book.cancelOrder(1).Error, OrderError::IdNotFound);
    EXPECT_TRUE(book.cancelOrder(2).ok());

    // Same again with resting bids.
    add(book, limit(5, Side::Buy, 100, 10));
    add(book, limit(6, Side::Buy, 100, 10));
    trades = add(book, limit(7, Side::Sell, 100, 4));
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 5, 7, 100, 4);

    trades = add(book, limit(8, Side::Sell, 100, 9));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 5, 8, 100, 6);
    expectTrade(trades[1], 6, 8, 100, 3);
}

TEST(OrderBook, BuyWalksLevelsStopsAtLimitAndRestsLeftover) {
    OrderBook book;
    add(book, limit(1, Side::Sell, 103, 10));
    add(book, limit(2, Side::Sell, 101, 10));
    add(book, limit(3, Side::Sell, 100, 10));

    Trades trades = add(book, limit(4, Side::Buy, 101, 25));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 4, 3, 100, 10);  // best price first
    expectTrade(trades[1], 4, 2, 101, 10);
    expectBest(book, 101, 103);  // 5 left over rests at its limit, 103 untouched

    // Exactly 5 rested: a sell of 6 gets 5 and rests 1.
    trades = add(book, limit(5, Side::Sell, 101, 6));
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 4, 5, 101, 5);
    expectBest(book, std::nullopt, 101);
}

TEST(OrderBook, SellWalksLevelsStopsAtLimitAndRestsLeftover) {
    OrderBook book;
    add(book, limit(1, Side::Buy, 97, 10));
    add(book, limit(2, Side::Buy, 99, 10));
    add(book, limit(3, Side::Buy, 100, 10));

    Trades trades = add(book, limit(4, Side::Sell, 99, 25));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 3, 4, 100, 10);
    expectTrade(trades[1], 2, 4, 99, 10);
    expectBest(book, 97, 99);

    trades = add(book, limit(5, Side::Buy, 99, 6));
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 5, 4, 99, 5);
    expectBest(book, 99, std::nullopt);
}

// ---------------------------------------------------------------- market orders

TEST(OrderBook, MarketOrderIgnoresPriceWalksLevelsAndNeverRests) {
    OrderBook book;
    EXPECT_TRUE(add(book, market(1, Side::Buy, 10)).empty());  // empty book: accepted, no fills
    expectBest(book, std::nullopt, std::nullopt);

    // A limit buy at 0 or a limit sell at 999 would never trade here.
    add(book, limit(2, Side::Sell, 100, 10));
    add(book, limit(3, Side::Sell, 105, 10));
    Trades trades = add(book, market(4, Side::Buy, 25, 0));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 4, 2, 100, 10);
    expectTrade(trades[1], 4, 3, 105, 10);
    expectBest(book, std::nullopt, std::nullopt);  // leftover 5 dropped
    EXPECT_EQ(book.cancelOrder(4).Error, OrderError::IdNotFound);

    add(book, limit(5, Side::Buy, 100, 10));
    add(book, limit(6, Side::Buy, 95, 10));
    trades = add(book, market(7, Side::Sell, 25, 999));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 5, 7, 100, 10);
    expectTrade(trades[1], 6, 7, 95, 10);
    expectBest(book, std::nullopt, std::nullopt);
    EXPECT_EQ(book.cancelOrder(7).Error, OrderError::IdNotFound);

    // A negative price is ignored too, not rejected.
    EXPECT_TRUE(add(book, market(8, Side::Sell, 10, -1)).empty());
}

// ---------------------------------------------------------------- validation

TEST(OrderBook, BadOrdersAreRejectedAndChangeNothing) {
    OrderBook book;
    add(book, limit(1, Side::Buy, 100, 10));
    add(book, limit(2, Side::Sell, 110, 10));

    // Each of these would trade or move the best price if it got in.
    const auto negative = static_cast<Quantity>(-5);  // wraps to a huge number
    expectRejected(book, limit(1, Side::Sell, 100, 5), OrderError::DuplicateId);
    expectRejected(book, limit(3, Side::Buy, 110, 0), OrderError::QuantityNonPositive);
    expectRejected(book, market(3, Side::Buy, 0), OrderError::QuantityNonPositive);
    expectRejected(book, limit(3, Side::Buy, 110, negative), OrderError::QuantityTooLarge);
    expectRejected(book, limit(3, Side::Sell, 0, 10), OrderError::PriceNonPositive);
    expectRejected(book, limit(3, Side::Sell, -100, 10), OrderError::PriceNonPositive);
    expectRejected(book, Order{3, Side::Buy, OrderType::Limit, 110, 10, 4},
                   OrderError::IncompleteArrival);
    expectBest(book, 100, 110);

    // ID 3 was never accepted, so it is still free to use.
    add(book, limit(3, Side::Buy, 105, 1));
    expectBest(book, 105, 110);
}

TEST(OrderBook, SmallestValidOrderIsAccepted) {
    OrderBook book;
    add(book, limit(1, Side::Buy, 1, 1));
    expectBest(book, 1, std::nullopt);
}

// ---------------------------------------------------------------- level quantities

TEST(OrderBook, LevelQuantityFollowsAddsFillsAndCancels) {
    for (Side side : {Side::Buy, Side::Sell}) {
        SCOPED_TRACE(side == Side::Buy ? "bids" : "asks");
        const Side other = side == Side::Buy ? Side::Sell : Side::Buy;
        OrderBook book;
        const auto expectQty = [&](Quantity expected) {
            const Quantity actual = book.getQuantityAt(side, 100);
            EXPECT_EQ(actual, expected);
        };

        expectQty(0);
        expectBest(book, std::nullopt, std::nullopt);  // asking must not create a level

        add(book, limit(1, side, 100, 10));
        add(book, limit(2, side, 100, 20));
        add(book, limit(3, side, 100, 30));
        expectQty(60);
        EXPECT_EQ(book.getQuantityAt(other, 100), 0);  // the other side is separate

        add(book, limit(4, other, 100, 4));  // order 1: 10 -> 6
        expectQty(56);
        EXPECT_TRUE(book.cancelOrder(1).ok());  // removes the 6 left, not the original 10
        expectQty(50);
        add(book, limit(5, other, 100, 25));  // fills order 2, takes 5 from order 3
        expectQty(25);

        add(book, limit(6, other, 100, 40));  // empties the level, 15 rests opposite
        expectQty(0);
        EXPECT_EQ(book.getQuantityAt(other, 100), 15);
    }
}

TEST(OrderBook, LevelQuantityCanExceedMaxOrderSize) {
    OrderBook book;
    for (OrderId id : {1, 2, 3}) add(book, limit(id, Side::Buy, 100, 1'000'000'000));
    const Quantity actual = book.getQuantityAt(Side::Buy, 100);
    EXPECT_EQ(actual, 3'000'000'000u);
}

// ---------------------------------------------------------------- modify

TEST(OrderBook, ModifyKeepsPlaceOnlyIfPriceSameAndNotGrowing) {
    struct Case { Quantity newQuantity; OrderId tradesFirst; };

    for (Side side : {Side::Buy, Side::Sell}) {
        SCOPED_TRACE(side == Side::Buy ? "bids" : "asks");
        const Side other = side == Side::Buy ? Side::Sell : Side::Buy;
        const auto restingId = [&](const Trade& t) {
            return side == Side::Buy ? t.GetBidTrade().orderId : t.GetAskTrade().orderId;
        };

        // Order 1 is ahead of order 2. Shrink, no change, then grow.
        for (Case c : {Case{5, 1}, Case{10, 1}, Case{20, 2}}) {
            SCOPED_TRACE("new quantity " + std::to_string(c.newQuantity));
            OrderBook book;
            add(book, limit(1, side, 100, 10));
            add(book, limit(2, side, 100, 10));
            const auto result = book.modifyOrder(1, 100, c.newQuantity);
            EXPECT_TRUE(result.ok());
            EXPECT_TRUE(result.value.empty());
            EXPECT_EQ(book.getQuantityAt(side, 100), c.newQuantity + 10);

            const Trades trades = add(book, limit(3, other, 100, 1));
            ASSERT_EQ(trades.size(), 1u);
            EXPECT_EQ(restingId(trades[0]), c.tradesFirst);
        }

        // Shrinking while changing price must still move the order.
        // Moving back to 100 puts it behind order 2.
        OrderBook book;
        add(book, limit(1, side, 100, 10));
        add(book, limit(2, side, 100, 10));
        EXPECT_TRUE(book.modifyOrder(1, 99, 5).ok());
        EXPECT_EQ(book.getQuantityAt(side, 99), 5u);
        EXPECT_EQ(book.getQuantityAt(side, 100), 10u);
        EXPECT_TRUE(book.modifyOrder(1, 100, 5).ok());
        EXPECT_EQ(book.getQuantityAt(side, 99), 0u);

        const Trades trades = add(book, limit(3, other, 100, 1));
        ASSERT_EQ(trades.size(), 1u);
        EXPECT_EQ(restingId(trades[0]), 2u);
    }
}

TEST(OrderBook, ModifyAfterPartialFillSetsRemainingQuantity) {
    OrderBook book;
    add(book, limit(1, Side::Sell, 100, 10));
    add(book, limit(2, Side::Buy, 100, 4));  // order 1 has 6 left

    EXPECT_TRUE(book.modifyOrder(1, 100, 3).ok());
    EXPECT_EQ(book.getQuantityAt(Side::Sell, 100), 3u);

    const Trades trades = add(book, limit(3, Side::Buy, 100, 10));
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 3, 1, 100, 3);
}

TEST(OrderBook, ModifyThatCrossesTradesAndRestsLeftover) {
    OrderBook book;
    add(book, limit(1, Side::Sell, 100, 10));
    add(book, limit(2, Side::Buy, 90, 10));

    const auto result = book.modifyOrder(2, 105, 15);
    EXPECT_TRUE(result.ok());
    ASSERT_EQ(result.value.size(), 1u);
    expectTrade(result.value[0], 2, 1, 100, 10);
    expectBest(book, 105, std::nullopt);
    EXPECT_EQ(book.getQuantityAt(Side::Buy, 105), 5u);

    EXPECT_TRUE(book.cancelOrder(2).ok());  // no second copy left behind at 90
    expectBest(book, std::nullopt, std::nullopt);
}

TEST(OrderBook, BadModifiesAreRejectedAndChangeNothing) {
    OrderBook book;
    add(book, limit(1, Side::Buy, 100, 10));
    add(book, limit(2, Side::Buy, 100, 10));

    const auto expectBadModify = [&](OrderId id, Price price, Quantity qty, OrderError reason) {
        const auto result = book.modifyOrder(id, price, qty);
        EXPECT_EQ(result.Error, reason);
        EXPECT_TRUE(result.value.empty());
    };
    expectBadModify(42, 100, 10, OrderError::IdNotFound);
    expectBadModify(1, 0, 10, OrderError::PriceNonPositive);
    expectBadModify(1, -1, 10, OrderError::PriceNonPositive);
    expectBadModify(1, 100, 0, OrderError::QuantityNonPositive);
    expectBadModify(1, 100, 1'000'000'001, OrderError::QuantityTooLarge);

    // Order 1 is untouched and still first in line.
    expectBest(book, 100, std::nullopt);
    EXPECT_EQ(book.getQuantityAt(Side::Buy, 100), 20u);
    const Trades trades = add(book, limit(3, Side::Sell, 100, 10));
    ASSERT_EQ(trades.size(), 1u);
    expectTrade(trades[0], 1, 3, 100, 10);
}

// ---------------------------------------------------------------- IOC orders

static Order ioc(OrderId id, Side side, Price price, Quantity qty) {
    return Order{id, side, OrderType::IOC, price, qty, qty};
}

TEST(OrderBook, IocStopsAtItsLimitAndDropsLeftover) {
    OrderBook book;
    add(book, limit(1, Side::Sell, 100, 10));
    add(book, limit(2, Side::Sell, 101, 5));
    add(book, limit(3, Side::Sell, 150, 50));

    Trades trades = add(book, ioc(4, Side::Buy, 101, 20));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 4, 1, 100, 10);
    expectTrade(trades[1], 4, 2, 101, 5);  // a price equal to the limit still trades
    expectBest(book, std::nullopt, 150);   // leftover 5 dropped, 150 untouched
    EXPECT_EQ(book.getQuantityAt(Side::Sell, 150), 50u);
    EXPECT_EQ(book.cancelOrder(4).Error, OrderError::IdNotFound);

    // Same again, selling into bids.
    OrderBook bidBook;
    add(bidBook, limit(1, Side::Buy, 100, 10));
    add(bidBook, limit(2, Side::Buy, 99, 5));
    add(bidBook, limit(3, Side::Buy, 50, 50));

    trades = add(bidBook, ioc(4, Side::Sell, 99, 20));
    ASSERT_EQ(trades.size(), 2u);
    expectTrade(trades[0], 1, 4, 100, 10);
    expectTrade(trades[1], 2, 4, 99, 5);
    expectBest(bidBook, 50, std::nullopt);
    EXPECT_EQ(bidBook.getQuantityAt(Side::Buy, 50), 50u);
    EXPECT_EQ(bidBook.cancelOrder(4).Error, OrderError::IdNotFound);
}

TEST(OrderBook, IocThatCannotTradeIsAcceptedAndLeavesNothing) {
    OrderBook book;
    EXPECT_TRUE(add(book, ioc(1, Side::Buy, 100, 10)).empty());  // empty book
    expectBest(book, std::nullopt, std::nullopt);

    add(book, limit(2, Side::Buy, 90, 10));
    add(book, limit(3, Side::Sell, 110, 10));
    EXPECT_TRUE(add(book, ioc(4, Side::Buy, 109, 10)).empty());
    EXPECT_TRUE(add(book, ioc(5, Side::Sell, 91, 10)).empty());
    expectBest(book, 90, 110);
}

TEST(OrderBook, IocNeedsAValidPrice) {
    OrderBook book;
    add(book, limit(1, Side::Buy, 100, 10));

    // A sell this cheap would trade if it got in.
    expectRejected(book, ioc(2, Side::Sell, 0, 10), OrderError::PriceNonPositive);
    expectRejected(book, ioc(2, Side::Sell, -1, 10), OrderError::PriceNonPositive);
    EXPECT_EQ(book.getQuantityAt(Side::Buy, 100), 10u);
}