//
// Created by Arad Ganir on 12/24/26.
//

#ifndef RIPTIDE_TRACKER_H
#define RIPTIDE_TRACKER_H
#include <limits>
#include <unordered_map>
#include <vector>
#include "riptide/orderbook.h"

struct LiveOrder {
    std::uint64_t startStep;
    OrderType type;
    Quantity original;
    Quantity remaining;
};

struct Sample {
    long long step = 0; // will later be replaced with a timestamp

    Price spread;
    double midPrices;
    Quantity qtyBestBid; // #amount of bids at the best price
    Quantity qtyBestAsk; // # amount of asks at the best price
    Quantity qtyAsks; // # Quantity of total asks
    Quantity qtyOrdersAsks;// # orders of total asks
    Quantity qtyBids; // # quantity of total bids
    Quantity qtyOrdersBids; // # orders of total bids
    Quantity restingOrders; // size of book (should be #qtyOrdersBids + #qtyOrdersAsks)

    bool hasBothSides() const{ return qtyAsks > 0 && qtyBids > 0; }
};

class Tracker {
public:
    void sample(const OrderBook& book, const std::uint64_t step);
    void onEvent(const Event& event, const std::uint64_t step); // will have a certain recording for EVERY EVENT
    void printMetrics();
private:
    std::unordered_map<OrderId, LiveOrder> liveOrders;

    // --------- Tracking Functions -------------
    double lastMid = 100;
    Price lastSpread = 0;
    Price getSpread(const OrderBook& book) ;
    double getMidPrice(const OrderBook& book) const;

    // --------- INITIALIZE COUNTERS ------------
    // 1. Orders:
    int acceptedOrders = 0;                                 // ACCEPT
    int completelyFilledOrders = 0;
    int partiallyFilledCancelled = 0;                       // CANCEL
    int cancelledWithoutTrading = 0;                        // CANCEL

    // 2. Cancels by Reason
    int cancelledByUser = 0;                                // CANCEL
    int cancelledLeftover = 0;                              // CANCEL
    int cancelledOrderModification = 0;                     // CANCEL

    // 3. Trading statistics
    int numberOfFills = 0;
    Quantity totalQuantityTraded = 0;
    Price runningTradeCost = 0;
    Price lowestPrice = std::numeric_limits<Price>::max();  // ACCEPT
    Price highestPrice = 0;                                 // ACCEPT
    Price lastPriceTraded = 0;

    // 4. Book States sampled every 100 actions!
    std::vector<Sample> samples;
};


#endif //RIPTIDE_TRACKER_H
