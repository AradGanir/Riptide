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
    void cancelOrder(ClientOrderId clientId) { exchange.cancelOrder(clientId, traderNumber); }
    void modify(ClientOrderId clientId, Price newPrice, Quantity newQuantity) { exchange.modifyOrder(clientId, newPrice, newQuantity, traderNumber); }



    virtual void onPrivate(const PrivateMessage& message) {}
    virtual void onPublic(const PublicMessage& message) {}


    void processInbox();

private:
    Exchange& exchange;
    Inbox inbox;
    TraderNumber traderNumber{};
    ClientOrderId nextClientId=1;

    void printMessage(const PrivateMessage& message) const;
    void printMessage(const PublicMessage& message) const;

};


#endif //RIPTIDE_TRADER_H
