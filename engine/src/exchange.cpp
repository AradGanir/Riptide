//
// Created by Arad Ganir on 12/27/26.
//
#include "riptide/exchange.h"
#include "riptide/utils.h"

void Exchange::marketOpen() {
    pushPublicMessage(PublicQuote{.bestBid = 0, .bestAsk = 0}); // 0 means that side is empty
}

void Exchange::requestPlaceOrder(OrderRequest &orderRequest, TraderNumber traderNumber) {
    actionQueue.push(ActionPlaceOrder{orderRequest, traderNumber});
}

void Exchange::requestCancelOrder(ClientOrderId clientId, TraderNumber traderNumber) {
    actionQueue.push(ActionCancelOrder{clientId, traderNumber});
}

void Exchange::requestModifyOrder(ClientOrderId clientId, Price newPrice, Quantity newQuantity,
    TraderNumber traderNumber) {
    actionQueue.push(ActionModifyOrder{clientId, newPrice, newQuantity, traderNumber});
}

void Exchange::placeOrder(const OrderRequest& orderRequest, TraderNumber traderNumber) {
    std::function<bool(OrderId a, OrderId b)> sameTrader;
    if (settings.SelfTradingAllowed) {
        sameTrader = [](OrderId a, OrderId b) { return false; };
    } else {
        // disallow self trading
        sameTrader = [this](OrderId a, OrderId b) {
            return orderOwners.at(a).trader == orderOwners.at(b).trader;
        };
    }


    OrderId orderId = nextOrderId++;
    Order order = Order{
        .id = orderId,
        .side = orderRequest.side,
        .type = orderRequest.orderType,
        .price = orderRequest.price.value_or(0),
        .initialQuantity = orderRequest.quantity,
        .remainingQuantity = orderRequest.quantity,
    };

    clientToOrder.at(traderNumber)[orderRequest.clientId] = orderId;
    orderOwners[orderId] = Owner{traderNumber, orderRequest.clientId};

    std::optional<OrderError> result = book.addOrder(order, sameTrader);
    if (result.has_value()) {
        pushPrivateMessage(ActionRejected{
            .actionType = ActionType::New,
            .orderId = orderRequest.clientId,
            .reason = result.value()
        }, traderNumber);
        forgetOrders(orderId); // A reject has no events, so publishEvents never sees it
    }
    publishEvents();
}

void Exchange::cancelOrder(ClientOrderId clientId, TraderNumber traderNumber) {
    if (clientToOrder.at(traderNumber).find(clientId) == clientToOrder.at(traderNumber).end()) {
        pushPrivateMessage(ActionRejected{
                    .actionType = ActionType::Cancel,
                    .orderId = clientId,
                    .reason = OrderError::IdNotFound
                }, traderNumber);
        return;
    }
    OrderId orderId = clientToOrder.at(traderNumber).at(clientId);
    std::optional<OrderError> result = book.cancelOrder(orderId);
    if (result.has_value()) {
        pushPrivateMessage(ActionRejected{
            .actionType = ActionType::Cancel,
            .orderId = clientId,
            .reason = result.value()
        }, traderNumber);
    }
    publishEvents();
}

void Exchange::modifyOrder(ClientOrderId clientId, Price newPrice, Quantity newQuantity, TraderNumber traderNumber) {
    std::function<bool(OrderId a, OrderId b)> sameTrader;
    if (settings.SelfTradingAllowed) {
        sameTrader = [](OrderId a, OrderId b) { return false; };
    } else {
        // disallow self trading
        sameTrader = [this](OrderId a, OrderId b) {
            return orderOwners.at(a).trader == orderOwners.at(b).trader;
        };
    }

    if (clientToOrder.at(traderNumber).find(clientId) == clientToOrder.at(traderNumber).end()) {
        pushPrivateMessage(ActionRejected{
                    .actionType = ActionType::Modify,
                    .orderId = clientId,
                    .reason = OrderError::IdNotFound
                }, traderNumber);
        return;
    }
    OrderId orderId = clientToOrder.at(traderNumber).at(clientId);
    std::optional<OrderError> result = book.modifyOrder(orderId, newPrice, newQuantity, sameTrader);
    if (result.has_value()) {
        pushPrivateMessage(ActionRejected{
            .actionType = ActionType::Modify,
            .orderId = clientId,
            .reason = result.value()
        }, traderNumber);
    }
    publishEvents();
}

// Take EVENT -> public/private messages

TraderNumber Exchange::registerTrader(std::vector<Message>& inbox) {
    TraderNumber traderNumber = nextTraderNumber++;
    inboxes[traderNumber] = &inbox;
    clientToOrder.try_emplace(traderNumber);
    return traderNumber;
}

void Exchange::pushPublicMessage(PublicMessage message) {
    for (auto& [_, inbox] : inboxes) {
        inbox->push_back(message);
    }
}

void Exchange::pushPrivateMessage(PrivateMessage message, TraderNumber traderNumber) {
    if (auto it = inboxes.find(traderNumber); it != inboxes.end()) { // should always be true, cant create a trader without registration
        it->second->push_back(message);
    }
}

void Exchange::pushTrackerMessage(Event event) {
    metrics.onEvent(event);
}

// API note: Handle PRIVATE before PUBLIC. That way, a user handles their own and then matches if the next matches that same id?

void Exchange::publishEvents() {
    std::vector<OrderId> potentialDeletions;
    Events events = book.takeEvents();
    bool nextIsReplacement = false;
    for (const auto& event : events) {
        std::visit(overloaded{
        [this, &nextIsReplacement](const EventAccepted& e) {
            pushTrackerMessage(e);
            Owner owner = orderOwners.at(e.id);
            if (nextIsReplacement) {
                pushPrivateMessage(OrderReplaced {
                    .orderId = owner.clientId,
                    .newPrice = e.price,
                    .newQuantity = e.quantity,
                }, owner.trader);
                nextIsReplacement = false;
            } else {
                pushPrivateMessage(OrderAccepted{
                .id = owner.clientId,
                .side = e.side,
                .type = e.type,
                .quantity = e.quantity,
                .price = e.price,
            }, owner.trader);
            }
        },[this, &potentialDeletions](const EventFilled& e) {
            pushTrackerMessage(e);
            potentialDeletions.push_back(e.buyerId);
            potentialDeletions.push_back(e.sellerId);

            Owner buyer = orderOwners.at(e.buyerId);
            Owner seller = orderOwners.at(e.sellerId);

            pushPrivateMessage(OrderFilled{
                .orderId = buyer.clientId,
                .side = Side::Buy,
                .price = e.price,
                .quantity = e.quantity,
                .liquidity = (e.aggressor == Side::Buy ? Liquidity::Taker : Liquidity::Maker),
            }, buyer.trader);
            pushPrivateMessage(OrderFilled{
                .orderId = seller.clientId,
                .side = Side::Sell,
                .price = e.price,
                .quantity = e.quantity,
                .liquidity = (e.aggressor == Side::Buy ? Liquidity::Maker : Liquidity::Taker),
            }, seller.trader);

            // Side, OrderId seller, OrderId quantity, quantity quantity, Price price
            pushPublicMessage(PublicTrade{
                .aggressor = e.aggressor,
                .price = e.price,
                .quantity = e.quantity,});
        }, [this](const EventReduced& e) {
            pushTrackerMessage(e);
            Owner owner = orderOwners.at(e.id);
            pushPrivateMessage(OrderReduced {
            .orderId = owner.clientId,
            .newQuantity = e.newQuantity,}, owner.trader);
        }, [this, &nextIsReplacement, &potentialDeletions](const EventCancelled& e) {
            pushTrackerMessage(e);
            // Side side, price price, quantity newTotal
            if (e.reason==CancellationReason::OrderModification) {
                nextIsReplacement = true;
            } else {
                Owner owner = orderOwners.at(e.id);
                pushPrivateMessage(OrderCancelled{
                .orderId = owner.clientId,
                    .quantity = e.quantity,
                    .reason = e.reason,
                }, owner.trader);
                potentialDeletions.push_back(e.id);
            }

        }, [this](const EventBookUpdate& e) {
            pushTrackerMessage(e);
            pushPublicMessage(PublicLevel {
                .side = e.side,
                .price = e.price,
                .newTotal = e.newTotal,
            });
        },
    }, event);
    }
    pushPublicMessage(PublicQuote {
        .bestBid = book.getBestPrice(Side::Buy).value_or(0),
        .bestAsk = book.getBestPrice(Side::Sell).value_or(0),
    });
    for (const auto& id : potentialDeletions) {
        if (!book.orderInOrders(id)) forgetOrders(id);
    }
}

void Exchange::forgetOrders(OrderId orderId) {
    auto owner = orderOwners.find(orderId);
    if (owner == orderOwners.end()) return;
    clientToOrder.at(owner->second.trader).erase(owner->second.clientId);
    orderOwners.erase(orderId);
}

bool Exchange::processNextAction() {
    if (actionQueue.empty()) return false;
    const Action action = actionQueue.front(); // A copy, because pop destroys the original
    actionQueue.pop();
    processAction(action);
    return true;
}

void Exchange::processAction(const Action &action) {
    std::visit(overloaded {
        [this](const ActionPlaceOrder& actionPlaceOrder) {
            placeOrder(actionPlaceOrder.orderRequest, actionPlaceOrder.traderNumber);
        }, [this] (const ActionCancelOrder& actionCancelOrder) {
            cancelOrder(actionCancelOrder.clientId, actionCancelOrder.traderNumber);
        }, [this] (const ActionModifyOrder& actionModifyOrder) {
            modifyOrder(actionModifyOrder.clientId, actionModifyOrder.newPrice, actionModifyOrder.newQuantity, actionModifyOrder.traderNumber);
        }
    }, action);
}
