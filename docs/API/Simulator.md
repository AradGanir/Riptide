# Simulator

Sets up a market and runs it. It owns the [[Exchange]] and one [[Noise trader]], and decides when the trader wakes
and when the book is sampled.

Describes the code as of 2026-12-29.
Code: `simulation/Simulator.h`, `simulation/Simulator.cpp`, and `apps/simulate.cpp` for the program that runs it

## Running

### `Simulator(unsigned seed)`

Creates the exchange and the trader, and passes the seed to the trader. The exchange is declared first in the
class because members are created in that order, and the trader registers with the exchange as soon as it exists.

### `void runBook(TimeStep length)`

1. Opens the market, which sends the trader its first message.
2. On each step, wakes the trader once. It reads its inbox and acts.
3. On every 100th step, samples the book for the [[Tracker]].

Steps count from 1 and stop before `length`, so `runBook(1'000'000)` runs 999,999 steps. This copies the old
simulator, so that the output could be compared with it.

The loop never has to check whether the trader has something to read. Every request sends its sender at least one
message, either a result or a reject, and the noise trader sends one request each time it acts. Its own replies
are what let it act on the next step.

A step is only the loop's counter. There is no simulated clock yet, and nothing in the exchange, the book or the
messages has a time.

### `printBook()` and `printMetrics()`

Print the final book and the tracker's results, both through the exchange.

## The same seed gives the same run

All randomness comes from the trader's generators, which start from the seed, and everything runs on one thread.
`SameSeedGivesTheSameRun` tests this.

It holds only for one C++ standard library. The C++ standard fixes what `std::mt19937` produces, but not how the
distributions turn it into sides and quantities, nor the order of an `std::unordered_map`, which the noise trader
uses to pick a cancel. With seed 42, libc++, which the Mac uses, gives 696,000 fills, and GCC's
library on Linux gives 696,216. The full libc++ output is in [[Step 4 Rewrite the simulator loop]].

## `apps/simulate.cpp`

Runs 1,000,000 actions with seed 42, prints the book and the metrics, and then the time taken and actions per
second. Only `runBook` is timed, not the printing. The time covers everything in the loop, including the trader's
decisions and the tracker, so it isn't a measurement of the matching engine alone.
