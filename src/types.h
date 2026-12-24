//
// Created by Arad Ganir on 12/11/26.
//

#ifndef RIPTIDE_TYPES_H
#define RIPTIDE_TYPES_H
#include <format>
#include <list>
#include <vector>
#include <optional>


using Price = std::int64_t;
using Quantity = std::uint64_t;
using OrderId = std::uint64_t;

enum class Side {
    Buy,
    Sell,
};

enum class OrderError {
    DuplicateId,
    IdNotFound,
    QuantityNonPositive,
    PriceNonPositive,
    IncompleteArrival,
    QuantityTooLarge,
};


enum class OrderType {
    Limit, // Must fill at specified price or better but can take any time, if order not filled right away gets added to book
    Market, // Must fill immediately, fills as much as possible available in market right away
    IOC,
};

inline std::string to_string(const OrderType orderType) {
    switch (orderType) {
        case OrderType::Limit:
            return "Limit";
        case OrderType::Market:
            return "Market";
        case OrderType::IOC:
            return "IOC";
    }
    return "Unknown";
}

enum class CancellationReason {
    UserCancelled,
    LeftoverOrder,
    OrderModification,
};

inline std::string to_string(const CancellationReason cancellationReason) {
    switch (cancellationReason) {
        case CancellationReason::UserCancelled:
            return "UserCancelled";
        case CancellationReason::LeftoverOrder:
            return "LeftoverOrder";
        case CancellationReason::OrderModification:
            return "OrderModification";
    }
    return "Unknown";
}


// TODO: change to a class with a constructor, then refactor what is broken. I be able to construct without having to type in remainingQuantity because that may be broken.
struct Order {
    OrderId id;
    Side side;
    OrderType orderType;
    Price price;
    Quantity initialQuantity;
    Quantity remainingQuantity = initialQuantity;

    void Fill(Quantity quantity) {
        if (quantity > remainingQuantity) {
            throw std::logic_error(std::format("Order ({}) cannot be filled for more than its remaining quantity ({}).", id, quantity));
        }
        remainingQuantity -= quantity;
    }
};

using OrderList = std::list<Order>;

struct TradeInfo {
    OrderId orderId;
    Price price;
    Quantity quantity;
};

class Trade {
public:
    Trade(const TradeInfo& bidTrade, const TradeInfo& askTrade) :
        bidTrade { bidTrade },
        askTrade { askTrade } {}

    const TradeInfo& GetBidTrade() const { return bidTrade;}
    const TradeInfo& GetAskTrade() const { return askTrade;}
private:
    TradeInfo bidTrade;
    TradeInfo askTrade;
};

using Trades = std::vector<Trade>;

struct LevelInfo {
    Quantity quantity;
    OrderList orderList;
};



template<typename T>
struct OrderResult {
    T value;
    std::optional<OrderError> Error;

    bool ok() const { return !Error.has_value(); }
};



#endif //RIPTIDE_TYPES_H
