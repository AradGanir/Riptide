// Sends the same random orders to OrderBook and to a simple reference book,
// and fails at the first difference.

#include <gtest/gtest.h>

#include <optional>
#include <random>
#include <sstream>
#include <vector>

#include "../src/order_book.h"

// Stores only a list of resting orders, oldest first. Everything else is
// worked out from scratch each time. Slow, but there is nothing to keep in sync.
class ReferenceBook {
public:
    OrderResult<Trades> addOrder(Order order) {
        if (find(order.id)) return {{}, OrderError::DuplicateId};
        if (order.remainingQuantity != order.initialQuantity) return {{}, OrderError::IncompleteArrival};
        if (order.initialQuantity == 0) return {{}, OrderError::QuantityNonPositive};
        if (order.initialQuantity > 1'000'000'000) return {{}, OrderError::QuantityTooLarge};
        if (order.orderType == OrderType::Limit && order.price <= 0) return {{}, OrderError::PriceNonPositive};

        Trades trades;
        while (order.remainingQuantity > 0) {
            const std::optional<std::size_t> match = bestMatch(order);
            if (!match) break;

            Order& other = resting[*match];
            const Quantity qty = std::min(order.remainingQuantity, other.remainingQuantity);
            const TradeInfo mine{order.id, other.price, qty};
            const TradeInfo theirs{other.id, other.price, qty};
            trades.push_back(order.side == Side::Buy ? Trade{mine, theirs} : Trade{theirs, mine});

            order.remainingQuantity -= qty;
            other.remainingQuantity -= qty;
            if (other.remainingQuantity == 0) resting.erase(resting.begin() + *match);
        }

        if (order.remainingQuantity > 0 && order.orderType == OrderType::Limit) resting.push_back(order);
        return {trades, std::nullopt};
    }

    OrderResult<bool> cancelOrder(OrderId id) {
        const std::optional<std::size_t> index = find(id);
        if (!index) return {false, OrderError::IdNotFound};
        resting.erase(resting.begin() + *index);
        return {true, std::nullopt};
    }

    std::optional<Price> getBest(Side side) const {
        std::optional<Price> best;
        for (const Order& o : resting) {
            if (o.side == side && (!best || isBetter(side, o.price, *best))) best = o.price;
        }
        return best;
    }

    Quantity getQuantityAt(Side side, Price price) const {
        Quantity total = 0;
        for (const Order& o : resting) {
            if (o.side == side && o.price == price) total += o.remainingQuantity;
        }
        return total;
    }

    const std::vector<Order>& orders() const { return resting; }

    OrderResult<Trades> modifyOrder(OrderId id, Price price, Quantity quantity) {
        const std::optional<std::size_t> index = find(id);
        if (!index) return {{}, OrderError::IdNotFound};
        if (price <= 0) return {{}, OrderError::PriceNonPositive};
        if (quantity == 0) return {{}, OrderError::QuantityNonPositive};
        if (quantity > 1'000'000'000) return {{}, OrderError::QuantityTooLarge};

        Order changed = resting[*index];
        if (price == changed.price && quantity <= changed.remainingQuantity) {
            resting[*index].remainingQuantity = quantity;  // keeps its place
            return {{}, std::nullopt};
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
            // Too expensive for a limit buy, or too cheap for a limit sell.
            if (incoming.orderType == OrderType::Limit && isBetter(incoming.side, o.price, incoming.price)) continue;
            if (!best || isBetter(o.side, o.price, resting[*best].price)) best = i;
        }
        return best;
    }
};

static void expectSameTrades(const Trades& actual, const Trades& expected) {
    ASSERT_EQ(actual.size(), expected.size()) << "number of trades";
    const auto same = [](const TradeInfo& a, const TradeInfo& b) {
        EXPECT_EQ(a.orderId, b.orderId);
        EXPECT_EQ(a.price, b.price);
        EXPECT_EQ(a.quantity, b.quantity);
    };
    for (std::size_t i = 0; i < actual.size(); ++i) {
        SCOPED_TRACE("trade " + std::to_string(i));
        same(actual[i].GetBidTrade(), expected[i].GetBidTrade());
        same(actual[i].GetAskTrade(), expected[i].GetAskTrade());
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

    for (int step = 0; step < steps; ++step) {
        const int action = random(1, 100);
        if (action <= 25) {
            const OrderId id = random(1, static_cast<int>(nextId));  // may be resting, gone or unused
            log << "cancel " << id << "\n";
            const auto actual = book.cancelOrder(id);
            const auto expected = reference.cancelOrder(id);
            EXPECT_EQ(actual.Error, expected.Error);
            EXPECT_EQ(actual.value, expected.value);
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
            const auto actual = book.modifyOrder(id, price, qty);
            const auto expected = reference.modifyOrder(id, price, qty);
            EXPECT_EQ(actual.Error, expected.Error);
            expectSameTrades(actual.value, expected.value);
        } else {
            const Quantity qty = random(1, 20);
            Order order{nextId++, random(0, 1) ? Side::Buy : Side::Sell,
                        random(1, 100) <= 15 ? OrderType::Market : OrderType::Limit,
                        random(1, maxPrice), qty, qty};

            // About 1 order in 10 gets one thing wrong with it.
            switch (random(1, 50)) {
                case 1: order.initialQuantity = order.remainingQuantity = 0; break;
                case 2: order.initialQuantity = order.remainingQuantity = 1'000'000'001; break;
                case 3: order.price = random(-1, 0); break;  // fine for a market order
                case 4: order.initialQuantity += 1; break;
                case 5: if (!reference.orders().empty()) order.id = reference.orders().front().id; break;
                default: break;
            }

            log << (order.orderType == OrderType::Limit ? "limit " : "market ")
                << (order.side == Side::Buy ? "buy " : "sell ") << "id=" << order.id << " price=" << order.price
                << " initial=" << order.initialQuantity << " remaining=" << order.remainingQuantity << "\n";

            const auto expected = reference.addOrder(order);
            const auto actual = book.addOrder(order);
            EXPECT_EQ(actual.Error, expected.Error);
            expectSameTrades(actual.value, expected.value);
        }

        EXPECT_EQ(book.getBestBid(), reference.getBest(Side::Buy));
        EXPECT_EQ(book.getBestAsk(), reference.getBest(Side::Sell));
        for (Price price = 1; price <= maxPrice; ++price) {
            for (Side side : {Side::Buy, Side::Sell}) {
                const Quantity actual = book.getQuantityAt(side, price);
                EXPECT_EQ(actual, reference.getQuantityAt(side, price))
                    << (side == Side::Buy ? "bids" : "asks") << " at " << price;
            }
        }

        if (::testing::Test::HasFailure()) {
            FAIL() << "The books disagree. Seed " << seed << ", step " << step
                   << ". The last line is the one that broke:\n" << log.str();
        }
    }
}

TEST(OrderBookFuzz, MatchesReferenceBook) {
    for (unsigned seed = 1; seed <= 500; ++seed) {
        runFuzz(seed);
        if (HasFailure()) return;
    }
}
