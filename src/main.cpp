#include "order_book.h"

#include <vector>

int main() {
    OrderBook book;

    // id, side, type, price, initial qty, remaining qty

    std::vector<Order> orders = {
        // asks
        {1,  Side::Sell, OrderType::Limit, 101, 10, 10},
        {2,  Side::Sell, OrderType::Limit, 101, 15, 15},
        {3,  Side::Sell, OrderType::Limit, 101, 5,  5},
        {4,  Side::Sell, OrderType::Limit, 102, 25, 25},
        {5,  Side::Sell, OrderType::Limit, 103, 40, 40},
        {6,  Side::Sell, OrderType::Limit, 103, 10, 10},
        {7,  Side::Sell, OrderType::Limit, 105, 50, 50},


        // bids
        {8,  Side::Buy, OrderType::Limit, 100, 20, 20},
        {9,  Side::Buy, OrderType::Limit, 100, 10, 10},
        {10, Side::Buy, OrderType::Limit, 99,  35, 35},
        {11, Side::Buy, OrderType::Limit, 98,  15, 15},
        {12, Side::Buy, OrderType::Limit, 98,  25, 25},
        {13, Side::Buy, OrderType::Limit, 96,  60, 60},


        {14, Side::Sell, OrderType::Market, 12, 100, 100},
    };
    for (Order& order : orders) {
        book.addOrder(order);
    }
    book.cancelOrder(12);
    book.modifyOrder(13, 96, 40);
    book.modifyOrder(7, 100, 10);

    book.printBook();
    book.printBuffer();
    return 0;
}
