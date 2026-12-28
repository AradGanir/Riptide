//
// Created by Arad Ganir on 12/26/26.
//

#include "riptide/level.h"

#include <cassert>

Level::Iterator Level::add(Order order) {
    orderList.push_back(order);
    total += order.remainingQuantity;
    return --orderList.end();
}

void Level::remove(Level::Iterator iterator) {
    total -= iterator->remainingQuantity;
    orderList.erase(iterator);
}

void Level::reduce(Iterator iterator, Quantity quantityReduced) {
    assert(quantityReduced < iterator->remainingQuantity);
    total -= quantityReduced;
    iterator->remainingQuantity -= quantityReduced;
}

void Level::fillFront(Quantity quantity) {
    assert(quantity <= orderList.front().remainingQuantity);
    orderList.front().remainingQuantity -= quantity;
    total -= quantity;
    if (orderList.front().remainingQuantity == 0) { orderList.pop_front(); }
}

Order& Level::front(){
    return orderList.front();
}

