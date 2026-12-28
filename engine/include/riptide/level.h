//
// Created by Arad Ganir on 12/26/26.
//

#ifndef RIPTIDE_LEVEL_H
#define RIPTIDE_LEVEL_H

#include "riptide/types.h"
#include <list>

class Level {
public:
    using Iterator = std::list<Order>::iterator;

    Iterator add(Order order);
    void remove(Iterator iterator);
    void reduce(Iterator iterator, Quantity quantityReduced); // quantity is quantity reduced by
    void fillFront(Quantity quantity);
    Order& front();
    Quantity totalQuantity() const { return total; }
    int orderCount() const { return static_cast<int>(orderList.size()); }
    bool empty() const { return orderList.empty(); }

private:
    std::list<Order> orderList;
    Quantity total{};
};


#endif //RIPTIDE_LEVEL_H
