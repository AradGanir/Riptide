//
// Created by Arad Ganir on 12/25/26.
//

#ifndef RIPTIDE_UTILS_H
#define RIPTIDE_UTILS_H

#include <cstdint>

template<class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};

#endif //RIPTIDE_UTILS_H
