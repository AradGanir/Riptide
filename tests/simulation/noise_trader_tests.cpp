// Checks what the noise trader remembers: its open orders and the mid.

#include <gtest/gtest.h>

#include <unordered_map>

#include "../engine/book_view.h"
#include "traders/noisetrader.h"

// ---------------------------------------------------------------- helpers

struct OpenOrders { using Owner = NoiseTrader; friend const auto& read(OpenOrders, const NoiseTrader&); };
struct Mid        { using Owner = NoiseTrader; friend const auto& read(Mid, const NoiseTrader&); };
struct Book       { using Owner = Exchange;    friend const auto& read(Book, const Exchange&); };

template struct Expose<OpenOrders, &NoiseTrader::idStore>;
template struct Expose<Mid, &NoiseTrader::midPrice>;
template struct Expose<Book, &Exchange::book>;

// Lets a test send chosen orders, and read the inbox without acting.
struct TestTrader : NoiseTrader {
    using NoiseTrader::NoiseTrader;
    using Trader::modify;
    using Trader::placeOrder;
    using Trader::processInbox;
};

using Orders = std::unordered_map<ClientOrderId, Quantity>;

// ---------------------------------------------------------------- open orders

TEST(NoiseTrader, OpenOrdersAlwaysMatchTheBook) {
    Exchange exchange;
    TestTrader trader(exchange, 42);
    exchange.marketOpen();
    trader.processInbox();

    for (int step = 0; step < 5'000; ++step) {
        trader.act();
        exchange.processNextAction();
        trader.processInbox();

        Orders resting;
        for (Side side : {Side::Buy, Side::Sell}) {
            for (const Order& order : restingOrders(read(Book{}, exchange), side)) {
                resting[order.id + 1] = order.remainingQuantity;  // OrderIds start at 0, the trader's at 1
            }
        }
        ASSERT_EQ(read(OpenOrders{}, trader), resting) << "after step " << step;
    }
}

// The trader once subtracted the new quantity instead of storing it.
TEST(NoiseTrader, ModifyStoresTheNewQuantity) {
    Exchange exchange;
    TestTrader trader(exchange, 42);
    const ClientOrderId id = trader.placeOrder(Side::Buy, OrderType::Limit, 100, 10);
    exchange.processNextAction();

    trader.modify(id, 100, 4);  // reduced
    exchange.processNextAction();
    trader.processInbox();
    EXPECT_EQ(read(OpenOrders{}, trader), (Orders{{id, 4}}));

    trader.modify(id, 101, 7);  // replaced
    exchange.processNextAction();
    trader.processInbox();
    EXPECT_EQ(read(OpenOrders{}, trader), (Orders{{id, 7}}));
}

// ---------------------------------------------------------------- mid

TEST(NoiseTrader, MidUsesOneMillionForAnEmptySide) {
    Exchange exchange;
    TestTrader trader(exchange, 42);
    exchange.marketOpen();
    trader.processInbox();
    EXPECT_EQ(read(Mid{}, trader), 1'000'000);

    trader.placeOrder(Side::Buy, OrderType::Limit, 900'000, 1);
    exchange.processNextAction();
    trader.processInbox();
    EXPECT_EQ(read(Mid{}, trader), 950'000);

    trader.placeOrder(Side::Sell, OrderType::Limit, 940'000, 1);
    exchange.processNextAction();
    trader.processInbox();
    EXPECT_EQ(read(Mid{}, trader), 920'000);
}
