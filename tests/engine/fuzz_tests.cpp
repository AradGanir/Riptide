// Sends the same random orders to OrderBook and to a simple reference book,
// and fails at the first difference.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <optional>
#include <random>
#include <sstream>
#include <vector>

#include "book_view.h"

// Stores only a list of resting orders, oldest first. Everything else is
// worked out from scratch each time. Slow, but there is nothing to keep in sync.
class ReferenceBook {
public:
    std::optional<OrderError> addOrder(Order order) {
        if (find(order.id)) return OrderError::DuplicateId;
        if (order.initialQuantity == 0) return OrderError::QuantityInvalid;
        if (order.initialQuantity > 1'000'000'000) return OrderError::QuantityInvalid;
        if (order.type != OrderType::Market && order.price <= 0) return OrderError::PriceInvalid;

        while (order.remainingQuantity > 0) {
            const std::optional<std::size_t> match = bestMatch(order);
            if (!match) break;

            Order& other = resting[*match];
            const Quantity qty = std::min(order.remainingQuantity, other.remainingQuantity);
            order.remainingQuantity -= qty;
            other.remainingQuantity -= qty;
            if (other.remainingQuantity == 0) resting.erase(resting.begin() + *match);
        }

        if (order.remainingQuantity > 0 && order.type == OrderType::Limit) resting.push_back(order);
        return std::nullopt;
    }

    std::optional<OrderError> cancelOrder(OrderId id) {
        const std::optional<std::size_t> index = find(id);
        if (!index) return OrderError::IdNotFound;
        resting.erase(resting.begin() + *index);
        return std::nullopt;
    }

    const std::vector<Order>& orders() const { return resting; }

    // One side's orders in the order they would trade: best price first, then oldest.
    std::vector<Order> restingOrders(Side side) const {
        std::vector<Order> result;
        for (const Order& o : resting) {
            if (o.side == side) result.push_back(o);
        }
        std::stable_sort(result.begin(), result.end(),
                         [&](const Order& a, const Order& b) { return isBetter(side, a.price, b.price); });
        return result;
    }

    std::optional<OrderError> modifyOrder(OrderId id, Price price, Quantity quantity) {
        const std::optional<std::size_t> index = find(id);
        if (!index) return OrderError::IdNotFound;
        if (price <= 0) return OrderError::PriceInvalid;
        if (quantity == 0) return OrderError::QuantityInvalid;
        if (quantity > 1'000'000'000) return OrderError::QuantityInvalid;

        Order changed = resting[*index];
        if (price == changed.price && quantity <= changed.remainingQuantity) {
            resting[*index].remainingQuantity = quantity;  // keeps its place
            return std::nullopt;
        }

        changed.price = price;
        changed.initialQuantity = changed.remainingQuantity = quantity;
        resting.erase(resting.begin() + *index);
        return addOrder(changed);
    }

private:
    std::vector<Order> resting;

    // Higher is better for a buy, lower is better for a sell.
    static bool isBetter(Side side, Price a, Price b) {
        return side == Side::Buy ? a > b : a < b;
    }

    std::optional<std::size_t> find(OrderId id) const {
        for (std::size_t i = 0; i < resting.size(); ++i) {
            if (resting[i].id == id) return i;
        }
        return std::nullopt;
    }

    // The resting order that trades next. Only a strictly better price replaces
    // the current pick, so at equal prices the oldest order wins.
    std::optional<std::size_t> bestMatch(const Order& incoming) const {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < resting.size(); ++i) {
            const Order& o = resting[i];
            if (o.side == incoming.side) continue;
            // Too expensive for this buy, or too cheap for this sell. Market orders take any price.
            if (incoming.type != OrderType::Market && isBetter(incoming.side, o.price, incoming.price)) continue;
            if (!best || isBetter(o.side, o.price, resting[*best].price)) best = i;
        }
        return best;
    }
};

static void expectSameOrders(const std::vector<Order>& actual, const std::vector<Order>& expected) {
    ASSERT_EQ(actual.size(), expected.size()) << "number of resting orders";
    for (std::size_t i = 0; i < actual.size(); ++i) {
        SCOPED_TRACE("order " + std::to_string(i) + ", next to trade first");
        EXPECT_EQ(actual[i].id, expected[i].id);
        EXPECT_EQ(actual[i].side, expected[i].side);
        EXPECT_EQ(actual[i].type, expected[i].type);
        EXPECT_EQ(actual[i].price, expected[i].price);
        EXPECT_EQ(actual[i].remainingQuantity, expected[i].remainingQuantity);
    }
}

// One random run. The same seed always gives the same orders.
static void runFuzz(unsigned seed) {
    constexpr int steps = 200;
    constexpr Price maxPrice = 10;  // few prices, so orders collide a lot

    std::mt19937 rng(seed);
    const auto random = [&](int low, int high) { return low + static_cast<int>(rng() % (high - low + 1)); };

    OrderBook book;
    ReferenceBook reference;
    OrderId nextId = 1;
    std::ostringstream log;  // printed only on failure

    // Turns an exception from the book into a failure, so the log below still gets printed.
    const auto attempt = [](auto action) -> std::optional<OrderError> {
        try {
            return action();
        } catch (const std::exception& e) {
            ADD_FAILURE() << "the book threw an exception: " << e.what();
            return std::nullopt;
        }
    };

    for (int step = 0; step < steps; ++step) {
        const int action = random(1, 100);
        if (action <= 25) {
            const OrderId id = random(1, static_cast<int>(nextId));  // may be resting, gone or unused
            log << "cancel " << id << "\n";
            const auto actual = attempt([&] { return book.cancelOrder(id); });
            const auto expected = reference.cancelOrder(id);
            EXPECT_EQ(actual, expected);
        } else if (action <= 45) {
            OrderId id = random(1, static_cast<int>(nextId));
            Price price = random(1, maxPrice);
            Quantity qty = random(1, 20);

            // Usually pick an order that is really resting, and half the time keep its price.
            const auto& orders = reference.orders();
            if (!orders.empty() && random(1, 10) <= 9) {
                const Order& target = orders[random(0, static_cast<int>(orders.size()) - 1)];
                id = target.id;
                if (random(0, 1)) price = target.price;
            }

            // About 1 modify in 10 gets one thing wrong with it.
            switch (random(1, 30)) {
                case 1: price = random(-1, 0); break;
                case 2: qty = 0; break;
                case 3: qty = 1'000'000'001; break;
                default: break;
            }

            log << "modify " << id << " price=" << price << " qty=" << qty << "\n";
            const auto actual = attempt([&] { return book.modifyOrder(id, price, qty); });
            const auto expected = reference.modifyOrder(id, price, qty);
            EXPECT_EQ(actual, expected);
        } else {
            const Quantity qty = random(1, 20);
            const int kind = random(1, 100);
            const OrderType type = kind <= 15 ? OrderType::Market : kind <= 30 ? OrderType::IOC : OrderType::Limit;
            Order order{nextId++, random(0, 1) ? Side::Buy : Side::Sell,
                        type, random(1, maxPrice), qty, qty};

            // About 1 order in 10 gets one thing wrong with it.
            switch (random(1, 50)) {
                case 1: order.initialQuantity = order.remainingQuantity = 0; break;
                case 2: order.initialQuantity = order.remainingQuantity = 1'000'000'001; break;
                case 3: order.price = random(-1, 0); break;  // fine for a market order
                case 4: order.initialQuantity += 1; break;
                case 5: if (!reference.orders().empty()) order.id = reference.orders().front().id; break;
                default: break;
            }

            log << (type == OrderType::Limit ? "limit " : type == OrderType::IOC ? "ioc " : "market ")
                << (order.side == Side::Buy ? "buy " : "sell ") << "id=" << order.id << " price=" << order.price
                << " initial=" << order.initialQuantity << " remaining=" << order.remainingQuantity << "\n";

            const auto expected = reference.addOrder(order);
            const auto actual = attempt([&] { return book.addOrder(order); });
            EXPECT_EQ(actual, expected);
        }

        // Compare every resting order, including its place in line. A wrong trade shows up here too.
        expectConsistent(book);
        for (Side side : {Side::Buy, Side::Sell}) {
            SCOPED_TRACE(std::string("resting ") + name(side) + " orders");
            expectSameOrders(restingOrders(book, side), reference.restingOrders(side));
        }

        if (::testing::Test::HasFailure()) {
            FAIL() << "The books disagree. Seed " << seed << ", step " << step
                   << ". The last line is the one that broke:\n" << log.str();
        }
    }
}

// 500 runs by default. Set FUZZ_RUNS for a longer check: each run is 200 random actions.
TEST(OrderBookFuzz, MatchesReferenceBook) {
    const char* setting = std::getenv("FUZZ_RUNS");
    const unsigned runs = setting ? std::stoul(setting) : 500;

    for (unsigned seed = 1; seed <= runs; ++seed) {
        runFuzz(seed);
        if (HasFailure()) return;
        if (seed % 50'000 == 0) std::cout << seed << " of " << runs << " runs done" << std::endl;
    }
}
