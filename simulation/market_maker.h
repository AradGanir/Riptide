//
// Created by Arad Ganir on 12/24/26.
//

#ifndef RIPTIDE_MARKET_MAKER_H
#define RIPTIDE_MARKET_MAKER_H
#include <cstdint>

using Cash = std::int64_t;
using Shares = std::int64_t;


class market_maker {
    // Must maintain a SINGLE SHARE of buy and SINGLE SHARE of sell at one price above the middle.
    // once middle moves (will keep track using the event stream) will CANCEL and MOVE his orders (we can do modify or straight-up cancell, idt it matters)
public:
    market_maker(Cash initialCash, Shares initialShares) : cash{initialCash}, shares{initialShares}{};
    void onEvent(); // Will this be the best way? I believe it WILL, with private helpers
    // In Go, id have channels and watchers I think. Here I cant do that with the tools I know. 
private:
    Cash cash;
    Shares shares;

};


#endif //RIPTIDE_MARKET_MAKER_H
