//
// Created by Arad Ganir on 12/28/26.
//

#ifndef RIPTIDE_TRADER_H
#define RIPTIDE_TRADER_H

#include <variant>
#include <vector>
#include "riptide/messages.h"
#include "riptide/exchange.h"
#include "riptide/types.h"


struct quantityAndIndex {
    Quantity quantity;
    std::size_t index;
};

struct IdStorage {
    std::unordered_map<ClientOrderId, quantityAndIndex> idStore;
    std::vector<ClientOrderId> orderIds;
    std::size_t add(ClientOrderId clientOrderId, Quantity quantity) {
        orderIds.push_back(clientOrderId);
        std::size_t index = orderIds.size() - 1;
        idStore[clientOrderId] = quantityAndIndex{quantity, index};
        return index;
    }
    void remove(ClientOrderId orderId) {
        std::size_t index = idStore[orderId].index;
        orderIds[index] = orderIds.back();
        orderIds.pop_back();
        if (index < orderIds.size()) idStore[orderIds[index]].index = index;
        idStore.erase(orderId);
    }
    std::size_t size() { return orderIds.size(); }
    void reduce(ClientOrderId orderId, Quantity quantity) {
        idStore[orderId].quantity = quantity;
        if (idStore[orderId].quantity == 0) {
            remove(orderId);
        }
    }

    void fill(ClientOrderId orderId, Quantity quantityFilled) {
        idStore[orderId].quantity -= quantityFilled;
        if (idStore[orderId].quantity == 0) {
            remove(orderId);
        }
    }

    bool empty() { return idStore.empty(); }

    ClientOrderId operator[](std::size_t index) { return orderIds[index]; }
};

class Trader {
public:
    explicit Trader(Exchange& exchange) : exchange{exchange}, traderNumber{exchange.registerTrader(inbox)} {}
    virtual ~Trader() = default;

    void wake();
    virtual void act() = 0;

protected:
    Trader(const Trader&) = delete;
    Trader& operator=(const Trader&) = delete;

    // Exchange Wrappers
    ClientOrderId placeOrder(Side side, OrderType orderType, std::optional<Price> price, Quantity quantity);
    void cancelOrder(ClientOrderId clientId) { exchange.requestCancelOrder(clientId, traderNumber); }
    void modify(ClientOrderId clientId, Price newPrice, Quantity newQuantity) { exchange.requestModifyOrder(clientId, newPrice, newQuantity, traderNumber); }



    virtual void onPrivate(const PrivateMessage& message) {}
    virtual void onPublic(const PublicMessage& message) {}


    void processInbox();
    IdStorage idStorage;

private:
    Exchange& exchange;
    Inbox inbox;
    TraderNumber traderNumber{};
    ClientOrderId nextClientId=1;

    void printMessage(const PrivateMessage& message) const;
    void printMessage(const PublicMessage& message) const;
};


#endif //RIPTIDE_TRADER_H
