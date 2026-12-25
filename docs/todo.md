---

kanban-plugin: board

---

## Now

- [ ] Turn the order and trade metrics back on
- [ ] Spread noise trader prices across the whole range


## Next: many traders

- [ ] Traders return actions instead of touching the book
- [ ] Simulator hands out every order ID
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
- [x] Get the tests compiling again ✅ 2026-12-25
- [x] Order book: limit, market, IOC, cancel, modify
- [x] Event stream
- [x] Fuzz testing, 100 million actions
- [x] Noise trader that places and cancels orders
- [x] Simulator that runs one trader




%% kanban:settings
```
{"kanban-plugin":"board","list-collapse":[false,false,false]}
```
%%