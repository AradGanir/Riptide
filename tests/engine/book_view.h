// Reads OrderBook's private fields, so the tests can check the book without
// needing extra functions on it. If one of those fields is renamed, change it here.

#ifndef RIPTIDE_BOOK_VIEW_H
#define RIPTIDE_BOOK_VIEW_H

#include <gtest/gtest.h>

#include <list>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <unordered_map>
#include <vector>

#include "riptide/orderbook.h"

// ---------------------------------------------------------------- access to private fields

// C++ ignores access rules in an explicit template instantiation. Each line at
// the bottom uses that to define one read() function for one private field.
template <typename Tag, auto Field>
struct Expose {
    friend const auto& read(Tag, const typename Tag::Owner& owner) { return owner.*Field; }
};

struct Bids   { using Owner = OrderBook; friend const auto& read(Bids, const OrderBook&); };
struct Asks   { using Owner = OrderBook; friend const auto& read(Asks, const OrderBook&); };
struct Ids    { using Owner = OrderBook; friend const auto& read(Ids, const OrderBook&); };
struct Queue  { using Owner = Level;     friend const auto& read(Queue, const Level&); };

template struct Expose<Bids, &OrderBook::bids>;
template struct Expose<Asks, &OrderBook::asks>;
template struct Expose<Ids, &OrderBook::orders>;
template struct Expose<Queue, &Level::orderList>;

// ---------------------------------------------------------------- what the tests read

inline const char* name(Side side) { return side == Side::Buy ? "buy" : "sell"; }

inline const auto& levels(const OrderBook& book, Side side) {
    return side == Side::Buy ? read(Bids{}, book) : read(Asks{}, book);
}

inline std::optional<Price> bestPrice(const OrderBook& book, Side side) {
    const auto& all = levels(book, side);
    if (all.empty()) return std::nullopt;
    return all.begin()->first;
}

inline Quantity quantityAt(const OrderBook& book, Side side, Price price) {
    const auto& all = levels(book, side);
    const auto it = all.find(price);
    return it == all.end() ? 0 : it->second.totalQuantity();
}

// One side's resting orders in the order they would trade: best price first, then oldest.
inline std::vector<Order> restingOrders(const OrderBook& book, Side side) {
    std::vector<Order> result;
    for (const auto& [price, level] : levels(book, side)) {
        for (const Order& order : read(Queue{}, level)) result.push_back(order);
    }
    return result;
}

// Checks that the levels, their totals and the ID map all agree with each other.
inline void expectConsistent(const OrderBook& book) {
    const auto& ids = read(Ids{}, book);
    std::size_t resting = 0;
    for (Side side : {Side::Buy, Side::Sell}) {
        for (const auto& [price, level] : levels(book, side)) {
            SCOPED_TRACE(std::string(name(side)) + " level at " + std::to_string(price));
            EXPECT_FALSE(level.empty()) << "an empty level was left in the book";
            Quantity total = 0;
            for (const Order& order : read(Queue{}, level)) {
                ++resting;
                total += order.remainingQuantity;
                EXPECT_EQ(order.side, side) << "order " << order.id << " rests on the wrong side";
                EXPECT_EQ(order.price, price) << "order " << order.id << " rests at the wrong price";
                EXPECT_GT(order.remainingQuantity, 0u) << "order " << order.id << " has nothing left";
                const auto it = ids.find(order.id);
                EXPECT_TRUE(it != ids.end() && &*it->second == &order)
                    << "the ID map doesn't lead to order " << order.id;
            }
            EXPECT_EQ(level.totalQuantity(), total) << "the level's total is wrong";
        }
    }
    EXPECT_EQ(ids.size(), resting) << "the ID map and the levels hold different orders";

    const auto bid = bestPrice(book, Side::Buy);
    const auto ask = bestPrice(book, Side::Sell);
    if (bid && ask) { EXPECT_LT(*bid, *ask) << "the best bid and ask should have traded"; }
}

// ---------------------------------------------------------------- printing, so failures are readable

inline void PrintTo(OrderError error, std::ostream* os) {
    switch (error) {
        case OrderError::DuplicateId: *os << "DuplicateId"; return;
        case OrderError::IdNotFound: *os << "IdNotFound"; return;
        case OrderError::QuantityInvalid: *os << "QuantityInvalid"; return;
        case OrderError::PriceInvalid: *os << "PriceInvalid"; return;
    }
    *os << "unknown error";
}

#endif //RIPTIDE_BOOK_VIEW_H
