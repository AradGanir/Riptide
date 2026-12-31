//
// Created by Arad Ganir on 12/30/26.
//

#ifndef RIPTIDE_RESQUESTS_H
#define RIPTIDE_RESQUESTS_H

#include "riptide/types.h"
#include "riptide/messages.h"

struct OrderRequest {
    ClientOrderId clientId;
    Side side;
    OrderType orderType;
    std::optional<Price> price;
    Quantity quantity;
};

struct ActionPlaceOrder {
    OrderRequest orderRequest;
    TraderNumber traderNumber;
};

struct ActionCancelOrder {
    ClientOrderId clientId;
    TraderNumber traderNumber;
};

struct ActionModifyOrder {
    ClientOrderId clientId;
    Price newPrice;
    Quantity newQuantity;
    TraderNumber traderNumber;
};

using Action = std::variant<ActionPlaceOrder, ActionCancelOrder, ActionModifyOrder>;

#endif //RIPTIDE_RESQUESTS_H
