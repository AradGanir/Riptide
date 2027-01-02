#include <chrono>
#include <iostream>
#include "Simulator.h"
#include "riptide/exchange.h"
#include "riptide/trader.h"

constexpr unsigned int SEED = 42;
constexpr long long ACTIONS = 1000000;

int main() {
    Simulator simulator(SEED);
    simulator.setSettings(Settings{.SelfTradingAllowed = false});

    const auto start = std::chrono::steady_clock::now();
    simulator.runBook(ACTIONS);
    const auto end = std::chrono::steady_clock::now();

    const double seconds = std::chrono::duration<double>(end - start).count();

    simulator.printBook();
    simulator.printMetrics();
    std::cout << "\nTime: " << seconds << " s\n"
              << "Actions per second: " << ACTIONS / seconds << "\n";
}