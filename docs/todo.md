---

kanban-plugin: board

---

## Now

- [ ] Spread noise trader prices across the whole range
- [ ] Long Term project vision


## Structure rewrite

- [ ] [[Step 1 Define the messages|Step 1: define the messages]]
- [ ] [[Step 2 Put the exchange in front of the book|Step 2: put the exchange in front of the book]]
- [ ] [[Step 3 Change the trader interface|Step 3: change the trader interface]]
- [ ] [[Step 4 Rewrite the simulator loop|Step 4: rewrite the simulator loop]]


## rewrite done

**Complete**
- [ ] [[Step 0 Get the tests passing|Step 0: get the tests passing]]


## After the rewrite

- [ ] [[06 Fix printBook on large values|Fix printBook on large values (any time)]]
- [ ] [[04 Merge the buy and sell code|Merge the buy and sell code]]
- [ ] [[05 Put mid and spread in the book|Put mid and spread in the book]]
- [ ] [[12 Give traders names|Give traders names]]


## Next: many traders

- [ ] Run many traders in turns, in a random order
- [ ] First market maker: fixed spread, tracks shares, cash and profit
- [ ] Share and loss limits, enforced by the exchange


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
- [x] [[08 Replace get_if chains with std visit|Replace get_if chains with std::visit]] ✅ 2026-12-25
- [x] Turn the order and trade metrics back on ✅ 2026-12-25
- [x] Get the tests compiling again ✅ 2026-12-25
- [x] Order book: limit, market, IOC, cancel, modify
- [x] Event stream
- [x] Fuzz testing, 100 million actions
- [x] Noise trader that places and cancels orders
- [x] Simulator that runs one trader




%% kanban:settings
```
{"kanban-plugin":"board","list-collapse":[false,false,false,false,false,false,false,false,false]}
```
%%