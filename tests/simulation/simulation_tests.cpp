// Checks the code that reacts to events: the tracker, the noise trader and the simulator.

#include <gtest/gtest.h>

#include <string>

#include "../../src/Simulator.h"

// ---------------------------------------------------------------- helpers

template <typename Print>
static std::string printed(Print print) {
    testing::internal::CaptureStdout();
    print();
    return testing::internal::GetCapturedStdout();
}

// Reads one number from the printed metrics, such as "Fills    12".
static double metric(const std::string& output, const std::string& name) {
    const auto start = output.find("\n" + name + "  ");
    if (start == std::string::npos) {
        ADD_FAILURE() << "no metric called " << name;
        return -1;
    }
    return std::stod(output.substr(start + 1 + name.size()));
}

static std::string run(unsigned seed, long long steps) {
    Simulator simulator(seed);
    simulator.runBook(steps);
    return printed([&] { simulator.printBook(); simulator.printMetrics(); });
}

// ---------------------------------------------------------------- ticket 08: every event type is handled

TEST(Tracker, CountsEveryKindOfEvent) {
    Tracker tracker;
    const Event events[] = {
        EventAccepted{1, Side::Buy, OrderType::Limit, 10, 100},
        EventAccepted{2, Side::Sell, OrderType::Limit, 4, 100},
        EventFilled{Side::Sell, 1, 2, 4, 100},                      // 2 is done, 1 has 6 left
        EventBookUpdate{Side::Buy, 100, 6},
        EventReduced{1, 5},
        EventCancelled{1, 5, CancellationReason::UserCancelled},    // had traded
        EventAccepted{3, Side::Buy, OrderType::Limit, 10, 90},
        EventCancelled{3, 10, CancellationReason::OrderModification},
        EventAccepted{3, Side::Buy, OrderType::Limit, 10, 91},
        EventReduced{3, 2},                                         // shrinking is not trading
        EventCancelled{3, 2, CancellationReason::UserCancelled},    // never traded
        EventAccepted{4, Side::Buy, OrderType::IOC, 2, 91},
        EventCancelled{4, 2, CancellationReason::LeftoverOrder},    // never traded
        EventAccepted{5, Side::Buy, OrderType::Limit, 1, 90},       // still live
    };
    for (const Event& event : events) tracker.onEvent(event, 1);

    const std::string output = printed([&] { tracker.printMetrics(); });
    EXPECT_EQ(metric(output, "Accepted"), 6);
    EXPECT_EQ(metric(output, "Completely filled"), 1);
    EXPECT_EQ(metric(output, "Partly filled, cancelled"), 1);
    EXPECT_EQ(metric(output, "Cancelled, never traded"), 2);
    EXPECT_EQ(metric(output, "Still live"), 1);
    EXPECT_EQ(metric(output, "By user"), 2);
    EXPECT_EQ(metric(output, "Leftover (market/IOC)"), 1);
    EXPECT_EQ(metric(output, "Modified"), 1);
    EXPECT_EQ(metric(output, "Fills"), 1);
    EXPECT_EQ(metric(output, "Quantity traded"), 4);
}

TEST(NoiseTrader, RemembersOnlyLiveOrders) {
    NoiseTrader trader(1);
    OrderBook book;
    trader.onEvent(EventAccepted{1, Side::Buy, OrderType::Limit, 10, 100}, 1);
    trader.onEvent(EventAccepted{2, Side::Sell, OrderType::Limit, 4, 100},1);
    trader.onEvent(EventFilled{Side::Sell, 1, 2, 4, 100}, 1);
    EXPECT_EQ(trader.cancelRandomOrder(book), 1u);  // the only one left, with 6

    trader.onEvent(EventReduced{1, 3},1);
    trader.onEvent(EventAccepted{3, Side::Sell, OrderType::Limit, 5, 100},1);
    trader.onEvent(EventFilled{Side::Sell, 1, 3, 3, 100},1);
    EXPECT_EQ(trader.cancelRandomOrder(book), 3u);

    trader.onEvent(EventCancelled{3, 2, CancellationReason::UserCancelled},1);
    EXPECT_TRUE(trader.emptyIdStore());
}

// ---------------------------------------------------------------- ticket 05: mid and spread

TEST(Tracker, AverageSpreadSkipsAnEmptySide) {
    OrderBook book;
    Tracker tracker;
    const auto addAndSample = [&](OrderId id, Side side, Price price) {
        Order order{id, side, OrderType::Limit, price, 1, 1};
        EXPECT_TRUE(book.addOrder(order).ok());
        tracker.sample(book, id);
    };
    addAndSample(1, Side::Buy, 100);   // no asks yet
    addAndSample(2, Side::Sell, 110);  // spread 10
    addAndSample(3, Side::Sell, 103);  // spread 3

    const std::string output = printed([&] { tracker.printMetrics(); });
    EXPECT_EQ(metric(output, "Samples with an empty side"), 1);
    EXPECT_EQ(metric(output, "Average spread"), 6.5);
}

// Update this one if you change how the noise trader picks prices.
TEST(NoiseTrader, PricesAreFiveFromTheMid) {
    OrderBook book;
    Order bid{1, Side::Buy, OrderType::Limit, 200, 1, 1};
    Order ask{2, Side::Sell, OrderType::Limit, 220, 1, 1};
    book.addOrder(bid);
    book.addOrder(ask);

    NoiseTrader trader(1);
    for (OrderId id = 3; id < 50; ++id) {
        const Price price = trader.nextOrder(book, id).price;
        EXPECT_TRUE(price == 205 || price == 215) << price;
    }
}

// ---------------------------------------------------------------- tickets 07, 09 and 11: whole runs

TEST(Simulator, SameSeedGivesTheSameRun) {
    EXPECT_EQ(run(42, 5'000), run(42, 5'000));
    EXPECT_NE(run(42, 5'000), run(43, 5'000));
}

TEST(Simulator, EveryAcceptedOrderEndsOnceOrIsStillLive) {
    const std::string output = run(42, 5'000);
    EXPECT_GT(metric(output, "Fills"), 0);
    EXPECT_GT(metric(output, "By user"), 0);
    EXPECT_EQ(metric(output, "Accepted"),
              metric(output, "Completely filled") + metric(output, "Partly filled, cancelled") +
              metric(output, "Cancelled, never traded") + metric(output, "Still live"));
}
