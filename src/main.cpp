#include <random>

#include "order_book.h"

#include <chrono>
#include "noise_trader.h"
#include <random>
#include "Simulator.h"

constexpr unsigned int SEED = 42;

int main() {
    Simulator simulator(SEED);
    simulator.runBook(100000);
}