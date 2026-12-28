// Checks the exact events, in order, that the book records for each action.

#include <gtest/gtest.h>

#include <optional>

#include "book_view.h"

// ---------------------------------------------------------------- helpers

static void add(OrderBook& book, OrderId id, Side side, OrderType type, Quantity qty, Price price) {
    Order order{id, side, type, price, qty, qty};
    EXPECT_EQ(book.addOrder(order), std::nullopt) << "order " << id << " was rejected";
}

// Checks every event since the last check. Taking them also clears them.
static void expectEvents(OrderBook& book, const Events& expected) {
    EXPECT_EQ(book.takeEvents(), expected);
}

// ---------------------------------------------------------------- step 1: accepted and resting

TEST(Events, RestingOrderIsAcceptedThenUpdatesItsLevel) {
    OrderBook book;
    add(book, 1, Side::Sell, OrderType::Limit, 10, 100);
    expectEvents(book, {
        EventAccepted{1, Side::Sell, OrderType::Limit, 10, 100},
        EventBookUpdate{Side::Sell, 100, 10},
    });

    add(book, 2, Side::Sell, OrderType::Limit, 5, 100);
    expectEvents(book, {
        EventAccepted{2, Side::Sell, OrderType::Limit, 5, 100},
        EventBookUpdate{Side::Sell, 100, 15},  // the level's total, not order 2's quantity
    });
}

TEST(Events, RejectedActionsRecordNothing) {
    OrderBook book;
    add(book, 1, Side::Buy, OrderType::Limit, 10, 100);
    book.takeEvents();

    Order noQuantity{2, Side::Buy, OrderType::Limit, 100, 0, 0};
    Order duplicate{1, Side::Sell, OrderType::Limit, 100, 5, 5};
    EXPECT_NE(book.addOrder(noQuantity), std::nullopt);
    EXPECT_NE(book.addOrder(duplicate), std::nullopt);
    EXPECT_NE(book.cancelOrder(42), std::nullopt);
    EXPECT_NE(book.modifyOrder(42, 100, 5), std::nullopt);
    EXPECT_NE(book.modifyOrder(1, 0, 5), std::nullopt);
    expectEvents(book, {});
}

// ---------------------------------------------------------------- step 2: fills

TEST(Events, LimitOrderTradesThenRestsItsLeftover) {
    OrderBook book;
    add(book, 1, Side::Sell, OrderType::Limit, 10, 100);
    book.takeEvents();

    add(book, 2, Side::Buy, OrderType::Limit, 15, 105);
    expectEvents(book, {
        EventAccepted{2, Side::Buy, OrderType::Limit, 15, 105},  // the full 15, before any fills
        EventFilled{Side::Buy, 2, 1, 10, 100},                   // at the resting price
        EventBookUpdate{Side::Sell, 100, 0},
        EventBookUpdate{Side::Buy, 105, 5},
    });
}

// ---------------------------------------------------------------- step 3: leftovers

TEST(Events, IocUpdatesTheBookAfterEveryFillThenCancelsItsLeftover) {
    OrderBook book;
    add(book, 1, Side::Sell, OrderType::Limit, 10, 100);
    add(book, 3, Side::Sell, OrderType::Limit, 10, 100);
    add(book, 4, Side::Sell, OrderType::Limit, 10, 101);
    book.takeEvents();

    add(book, 2, Side::Buy, OrderType::IOC, 25, 100);
    expectEvents(book, {
        EventAccepted{2, Side::Buy, OrderType::IOC, 25, 100},
        EventFilled{Side::Buy, 2, 1, 10, 100},
        EventBookUpdate{Side::Sell, 100, 10},
        EventFilled{Side::Buy, 2, 3, 10, 100},
        EventBookUpdate{Side::Sell, 100, 0},
        EventCancelled{2, 5, CancellationReason::LeftoverOrder},
    });
}

TEST(Events, MarketOrderHasNoPriceAndCancelsOnlyARealLeftover) {
    OrderBook book;
    add(book, 1, Side::Buy, OrderType::Limit, 10, 100);
    book.takeEvents();

    // Fully filled, so nothing is cancelled. The price passed in must not leak out.
    add(book, 2, Side::Sell, OrderType::Market, 4, 999);
    expectEvents(book, {
        EventAccepted{2, Side::Sell, OrderType::Market, 4, std::nullopt},
        EventFilled{Side::Sell, 1, 2, 4, 100},  // the buyer comes first, even when it was resting
        EventBookUpdate{Side::Buy, 100, 6},
    });

    add(book, 3, Side::Sell, OrderType::Market, 8, 0);
    expectEvents(book, {
        EventAccepted{3, Side::Sell, OrderType::Market, 8, std::nullopt},
        EventFilled{Side::Sell, 1, 3, 6, 100},
        EventBookUpdate{Side::Buy, 100, 0},
        EventCancelled{3, 2, CancellationReason::LeftoverOrder},
    });
}

// ---------------------------------------------------------------- step 4: cancel

TEST(Events, CancelReportsWhatWasLeft) {
    for (Side side : {Side::Buy, Side::Sell}) {
        SCOPED_TRACE(name(side));
        const Side other = side == Side::Buy ? Side::Sell : Side::Buy;
        OrderBook book;
        add(book, 1, side, OrderType::Limit, 10, 100);
        add(book, 2, side, OrderType::Limit, 5, 100);
        add(book, 3, other, OrderType::Limit, 4, 100);  // order 1 has 6 left
        book.takeEvents();

        EXPECT_EQ(book.cancelOrder(1), std::nullopt);
        expectEvents(book, {
            EventCancelled{1, 6, CancellationReason::UserCancelled},
            EventBookUpdate{side, 100, 5},
        });

        EXPECT_EQ(book.cancelOrder(2), std::nullopt);
        expectEvents(book, {
            EventCancelled{2, 5, CancellationReason::UserCancelled},
            EventBookUpdate{side, 100, 0},
        });
        // Reporting a total of 0 must not leave an empty level behind.
        EXPECT_EQ(bestPrice(book, Side::Buy), std::nullopt);
        EXPECT_EQ(bestPrice(book, Side::Sell), std::nullopt);
    }
}

// ---------------------------------------------------------------- step 5: modify

TEST(Events, ShrinkingIsReducedNotCancelled) {
    OrderBook book;
    add(book, 1, Side::Sell, OrderType::Limit, 10, 100);
    add(book, 3, Side::Sell, OrderType::Limit, 10, 100);
    book.takeEvents();

    EXPECT_EQ(book.modifyOrder(1, 100, 4), std::nullopt);
    expectEvents(book, {
        EventReduced{1, 4},
        EventBookUpdate{Side::Sell, 100, 14},
    });
}

TEST(Events, OtherModifiesAreCancelledThenAccepted) {
    OrderBook book;
    add(book, 1, Side::Sell, OrderType::Limit, 10, 100);
    book.takeEvents();

    EXPECT_EQ(book.modifyOrder(1, 99, 10), std::nullopt);
    expectEvents(book, {
        EventCancelled{1, 10, CancellationReason::OrderModification},
        EventBookUpdate{Side::Sell, 100, 0},
        EventAccepted{1, Side::Sell, OrderType::Limit, 10, 99},
        EventBookUpdate{Side::Sell, 99, 10},
    });
}

// ---------------------------------------------------------------- takeEvents

TEST(Events, PileUpUntilTaken) {
    OrderBook book;
    add(book, 1, Side::Buy, OrderType::Limit, 10, 100);
    EXPECT_EQ(book.cancelOrder(1), std::nullopt);
    EXPECT_EQ(book.takeEvents().size(), 4u);
    EXPECT_TRUE(book.takeEvents().empty());
}

TEST(Events, ModifyThatCrossesIsAcceptedBeforeItFills) {
    OrderBook book;
    add(book, 1, Side::Sell, OrderType::Limit, 10, 100);
    add(book, 2, Side::Buy, OrderType::Limit, 10, 90);
    book.takeEvents();

    EXPECT_EQ(book.modifyOrder(2, 105, 15), std::nullopt);
    expectEvents(book, {
        EventCancelled{2, 10, CancellationReason::OrderModification},
        EventBookUpdate{Side::Buy, 90, 0},
        EventAccepted{2, Side::Buy, OrderType::Limit, 15, 105},  // the full 15, before any fills
        EventFilled{Side::Buy, 2, 1, 10, 100},
        EventBookUpdate{Side::Sell, 100, 0},
        EventBookUpdate{Side::Buy, 105, 5},
    });
}

// Tickets 01 and 04: both sides must publish the same events, mirrored.
TEST(Events, SweepingTwoLevelsLooksTheSameFromBothSides) {
    for (Side resting : {Side::Buy, Side::Sell}) {
        SCOPED_TRACE(name(resting));
        const bool buying = resting == Side::Sell;  // the incoming order's side
        const Side incoming = buying ? Side::Buy : Side::Sell;
        const Price second = buying ? 101 : 99;
        const auto fill = [&](OrderId restingId, Price price) {
            return buying ? EventFilled{incoming, 3, restingId, 10, price} : EventFilled{incoming, restingId, 3, 10, price};
        };

        OrderBook book;
        add(book, 1, resting, OrderType::Limit, 10, 100);
        add(book, 2, resting, OrderType::Limit, 10, second);
        book.takeEvents();

        add(book, 3, incoming, OrderType::Limit, 25, second);
        expectEvents(book, {
            EventAccepted{3, incoming, OrderType::Limit, 25, second},
            fill(1, 100),
            EventBookUpdate{resting, 100, 0},
            fill(2, second),
            EventBookUpdate{resting, second, 0},
            EventBookUpdate{incoming, second, 5},
        });
    }
}
