//
// Created by Arad Ganir on 12/24/26.
//

#include "riptide/tracker.h"
#include "riptide/utils.h"
#include <format>
#include <iostream>

void Tracker::sample(const OrderBook& book, const std::uint64_t step) {
    const auto bestBid = book.getBestPrice(Side::Buy);
    const auto bestAsk = book.getBestPrice(Side::Sell);

    lastSpread = getSpread(book);
    lastMid = getMidPrice(book);

    Sample s;
    s.step = step;
    s.spread = lastSpread;
    s.midPrices = lastMid;
    s.qtyBestBid = bestBid ? book.quantityAt(Side::Buy, *bestBid) : 0;
    s.qtyBestAsk = bestAsk ? book.quantityAt(Side::Sell, *bestAsk) : 0;
    s.qtyAsks = book.totalQuantity(Side::Sell);
    s.qtyOrdersAsks = book.orderCount(Side::Sell);
    s.qtyBids = book.totalQuantity(Side::Buy);
    s.qtyOrdersBids = book.orderCount(Side::Buy);
    s.restingOrders = s.qtyOrdersBids + s.qtyOrdersAsks;
    samples.push_back(s);
}


void Tracker::onEvent(const Event& event) {
    std::visit(overloaded {
        [this](const EventAccepted &accepted) {
            acceptedOrders++;
            liveOrders[accepted.id] = LiveOrder{ accepted.type, accepted.quantity, accepted.quantity};
        },
        [this](const EventFilled &filled) {
            numberOfFills++;
            totalQuantityTraded += filled.quantity;
            runningTradeCost += filled.price * static_cast<Price>(filled.quantity);
            lowestPrice = std::min(lowestPrice, filled.price);
            highestPrice = std::max(highestPrice, filled.price);
            lastPriceTraded = filled.price;

            // A fill changes two orders: the buyer's and the seller's
            for (const OrderId id : {filled.buyerId, filled.sellerId}) {
                LiveOrder& order = liveOrders.at(id);
                order.remaining -= filled.quantity;
                if (order.remaining == 0) {
                    completelyFilledOrders++;
                    liveOrders.erase(id);
                }
            }
        },
        [this] (const EventReduced &reduced) {
            LiveOrder& order = liveOrders.at(reduced.id);
            order.original -= order.remaining - reduced.newQuantity;
            order.remaining = reduced.newQuantity;
        },
        [this] (const EventCancelled &cancelled) {
            const LiveOrder& order = liveOrders.at(cancelled.id);
            const bool neverTraded = order.original == order.remaining;

            switch (cancelled.reason) {
                case CancellationReason::LeftoverOrder:
                    cancelledLeftover++;
                    break;
                case CancellationReason::UserCancelled:
                    cancelledByUser++;
                    break;
                case CancellationReason::OrderModification:
                    cancelledOrderModification++;
                    break;
                case CancellationReason::SelfTrade:
                    cancelledSelfTrading++;
            }

            // A modify isn't the end of an order, so it doesn't count here
            if (cancelled.reason != CancellationReason::OrderModification) {
                if (neverTraded) cancelledWithoutTrading++;
                else partiallyFilledCancelled++;
            }
            liveOrders.erase(cancelled.id);
        },
        [this] (const EventBookUpdate &bookUpdate) { /* No book update tracking */ }
    }, event);
}

void Tracker::printMetrics() {
    const auto row = [](const std::string& name, const auto& value) {
        std::cout << std::format("{:<28}{:>12}\n", name, value);
    };
    const auto decimal = [](double value) { return std::format("{:.2f}", value); };

    std::cout << "\n--------------- ORDERS ---------------\n";
    row("Accepted", acceptedOrders);
    row("Completely filled", completelyFilledOrders);
    row("Partly filled, cancelled", partiallyFilledCancelled);
    row("Cancelled, never traded", cancelledWithoutTrading);
    row("Still live", liveOrders.size());

    std::cout << "\n--------------- CANCELS --------------\n";
    row("By user", cancelledByUser);
    row("Leftover (market/IOC)", cancelledLeftover);
    row("Modified", cancelledOrderModification);
    row("Self-Trading", cancelledSelfTrading);

    std::cout << "\n--------------- TRADING --------------\n";
    row("Fills", numberOfFills);
    row("Quantity traded", totalQuantityTraded);
    if (numberOfFills > 0) {
        row("Average price", decimal(static_cast<double>(runningTradeCost) / totalQuantityTraded));
        row("Lowest price", lowestPrice);
        row("Highest price", highestPrice);
        row("Last price", lastPriceTraded);
    }

    // Skip samples with an empty side: their spread is only a repeat
    Price totalSpread = 0;
    std::size_t validSamples = 0;
    for (const Sample& s : samples) {
        if (!s.hasBothSides()) continue;
        totalSpread += s.spread;
        validSamples++;
    }

    std::cout << "\n---------------- BOOK ----------------\n";
    row("Samples", samples.size());
    row("Samples with an empty side", samples.size() - validSamples);
    if (validSamples > 0) {
        row("Average spread", decimal(static_cast<double>(totalSpread) / validSamples));
    }
}

Price Tracker::getSpread(const OrderBook& book) {
    const auto bestBid = book.getBestPrice(Side::Buy);
    const auto bestAsk = book.getBestPrice(Side::Sell);

    if (bestBid && bestAsk) {
        return *bestAsk - *bestBid;
    }
    return lastSpread;
}

Price Tracker::getMidPrice(const OrderBook& book) const {
    const auto bestBid = book.getBestPrice(Side::Buy);
    const auto bestAsk = book.getBestPrice(Side::Sell);

    if (!bestBid || !bestAsk) return lastMid;
    return (*bestBid + *bestAsk) / 2.0;
}