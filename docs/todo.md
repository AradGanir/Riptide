---

kanban-plugin: board

---

## Now

- [ ] Spread noise trader prices across the whole range
- [ ] Long Term project vision


## Code cleanup: order book

- [ ] [[01 Report trades once|Report trades once]]
- [ ] [[02 Stop addOrder changing the caller's order|Stop addOrder changing the caller's order]]
- [ ] [[03 Add the aggressor to EventFilled|Add the aggressor to EventFilled]]
- [ ] [[04 Merge the buy and sell code|Merge the buy and sell code]]
- [ ] [[05 Put mid and spread in the book|Put mid and spread in the book]]
- [ ] [[06 Fix printBook on large values|Fix printBook on large values]]


## Code cleanup: events

- [ ] [[07 Separate the step, order ID and time|Separate the step, order ID and time]]
- [ ] [[08 Replace get_if chains with std visit|Replace get_if chains with std::visit]]
- [ ] [[09 Traders return actions|Traders return actions]]
- [ ] [[10 Update on events, then act once|Update on events, then act once]]
- [ ] [[11 Send rejections to the trader|Send rejections to the trader]]
- [ ] [[12 Give traders names|Give traders names]]


## Next: many traders

- [ ] Traders only track their own orders
- [ ] Run many traders in turns, in a random order
- [ ] First market maker: fixed spread, tracks shares, cash and profit
- [ ] Share and loss limits, enforced by the simulator


## Later: a realistic market

- [ ] Settings file for trader mix, volatility and order rates
- [ ] Hidden "true" price that moves over time
- [ ] Informed traders who can see the true price
- [ ] Simulated clock with a delay per trader
- [ ] Save runs to a file and plot them
- [ ] Check the market behaves like a real one


## Later: engine speed

- [ ] Measure latency: p50, p99, p99.9
- [ ] No new memory while matching
- [ ] Decision log with before and after numbers


## Later: agents and research

- [ ] Python bindings
- [ ] Avellaneda-Stoikov market maker
- [ ] Run any agent over many seeds and compare results
- [ ] Markouts: where does each agent's profit come from?
- [ ] RL market maker
- [ ] RL vs Avellaneda-Stoikov on unseen markets
- [ ] README with results and plots


## Done

**Complete**
- [x] Turn the order and trade metrics back on ✅ 2026-12-25
- [x] Get the tests compiling again ✅ 2026-12-25
- [x] Order book: limit, market, IOC, cancel, modify
- [x] Event stream
- [x] Fuzz testing, 100 million actions
- [x] Noise trader that places and cancels orders
- [x] Simulator that runs one trader




%% kanban:settings
```
{"kanban-plugin":"board","list-collapse":[false,false,false,false,false,false,false,false]}
```
%%