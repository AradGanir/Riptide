//
// Created by Arad Ganir on 12/28/26.
//

#include "riptide/trader.h"
#include "riptide/utils.h"

#include <iostream>
#include <utility>

namespace {
    const char* name(const Side side) {return side == Side::Buy ? "buy" : "sell";}

    std::string priceText(const std::optional<Price> price) {
        return price ? std::to_string(*price) : "MKT";
    }
}

ClientOrderId Trader::placeOrder(Side side, OrderType orderType, std::optional<Price> price, Quantity quantity) {
    const ClientOrderId clientId = nextClientId++;
    OrderRequest request{clientId, side, orderType, price, quantity};
    exchange.placeOrder(request, traderNumber);
    return clientId;
}

void Trader::processInbox() {
    const Inbox messages = std::exchange(inbox, {});
    for (const auto& message : messages) {
        std::cout << "trader " << traderNumber << ": ";
        std::visit(overloaded {
            [this](const PrivateMessage& m) {
                // onPrivate(m);
                printMessage(m);
            }, [this](const PublicMessage& m) {
                // onPublic(m);
                printMessage(m);
            }
        }, message);
    }
}

void Trader::printMessage(const PublicMessage &message) const {
    std::visit(overloaded {
        [](const PublicTrade& m) {
            std::cout << "public trade " << m.quantity << "@" << m.price << ", aggressor " << name(m.aggressor) << "\n";
        }, [](const PublicLevel& m) {
            std::cout << "public level "<< name(m.side) << " " << m.price << ", total " << m.newTotal << "\n";
        }, [](const PublicQuote& m) {
            std::cout << "public quote best bid " << m.bestBid << ", best ask " << m.bestAsk << "\n";
        }
    }, message);
}

void Trader::printMessage(const PrivateMessage& message) const {
    std::visit(overloaded{
        [](const OrderAccepted& m) {
            std::cout << "order " << m.id << " accepted, " << name(m.side) << " " << to_string(m.type)
                      << " " << m.quantity << "@" << priceText(m.price) << "\n";
        },
        [](const OrderFilled& m) {
            std::cout << "order " << m.orderId << " filled, " << name(m.side) << " " << m.quantity << "@" << m.price
                      << (m.liquidity == Liquidity::Maker ? " maker" : " taker") << "\n";
        },
        [](const OrderReduced& m) {
            std::cout << "order " << m.orderId << " reduced to " << m.newQuantity << "\n";
        },
        [](const OrderReplaced& m) {
            std::cout << "order " << m.orderId << " replaced, now " << m.newQuantity << "@" << priceText(m.newPrice) << "\n";
        },
        [](const OrderCancelled& m) {
            std::cout << "order " << m.orderId << " cancelled, " << m.quantity << " left, " << to_string(m.reason) << "\n";
        },
        [](const ActionRejected& m) {
            std::cout << "request for order " << m.orderId << " rejected, " << to_string(m.reason) << "\n";
        },
    }, message);
}

void Trader::wake() {
    if (inbox.empty()) return;
    processInbox();
    act();
}