//
// Created by Arad Ganir on 12/9/26.
//

#include "LOB.h"

#include <format>
#include <list>

enum class OrderType {
    GoodTillCancel,
    FillAndKill
};

enum class Side {
    Buy,
    Sell,
};

using Price = std::int32_t;
using Quantity = std::uint32_t;
using OrderId = std::uint64_t;

struct LeveInfo {
    Price price_;
    Quantity quantity_;
};

using LevelInfos = std::vector<LeveInfo>;
class OrderbookLevelInfos {
public:
    OrderbookLevelInfos(const LevelInfos& bids, const LevelInfos& asks) : bids_(bids), asks_(asks) {}
    const LevelInfos& GetBids() const {return bids_;}
    const LevelInfos& GetAsks() const {return asks_;}

private:
    LevelInfos bids_;
    LevelInfos asks_;
};

class Order {
public:
    Order(OrderType orderType, OrderId orderId, Side side, Price price, Quantity quantity)
    : orderType_{orderType}
    , orderId_ {orderId}
    , side_{side}
    , price_{price}
    , initialQuantity_{quantity}
    , remainingQuantity{quantity}
    {}
    OrderId GetOrderId() const { return orderId_;}
    Side GetSide() const { return side_;}
    Price GetPrice() const { return price_;}
    OrderType GetOrderType() const { return orderType_;}
    Quantity GetInitialQuantity() const { return initialQuantity_;}
    Quantity GetRemainingQuantity() const { return remainingQuantity;}
    Quantity GetFilledQuantity() const { return GetRemainingQuantity() - GetInitialQuantity();}

    void Fill(Quantity quantity) {
        if (quantity > GetRemainingQuantity())
            throw std::logic_error(std::format("Order ({}) cannot be filled for more than its remaining quantity ({}).", GetOrderId(), GetRemainingQuantity()));

        remainingQuantity -= quantity;
    }

private:
    OrderType orderType_;
    OrderId orderId_;
    Side side_;
    Price price_;
    Quantity initialQuantity_;
    Quantity remainingQuantity;

};

using OrderPointer = std::shared_ptr<Order>;
using OrderPointers = std::list<OrderPointer>;

