---

kanban-plugin: board

---

## Now

- [ ] Long Term project vision
- [ ] MarketMaker


## After the rewrite



## Next: many traders

- [ ] Decide which messages make a trader act, so the queue doesn't grow forever ([[Step 4 Rewrite the simulator loop|step 4]])
- [ ] Move the open orders and mid code out of the noise trader, so every trader shares it
- [ ] Run many traders at once, each waking when it receives a message
- [ ] First market maker: fixed spread, tracks shares, cash and profit
- [ ] Share and loss limits, enforced by the exchange


## Later: a realistic market

- [ ] Settings file for trader mix, volatility and order rates
- [ ] Hidden "true" price that moves over time
- [ ] Informed traders who can see the true price
- [ ] Give each trader a delay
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


## rewrite done

**Complete**
- [x] [[Step 0 Get the tests passing|Step 0: get the tests passing]] ✅ 2026-12-28
- [x] [[Step 1 Define the messages|Step 1: define the messages]] ✅ 2026-12-28
- [x] [[Step 2 Put the exchange in front of the book|Step 2: put the exchange in front of the book]] ✅ 2026-12-29
- [x] [[Step 3 Change the trader interface|Step 3: build traders on the base class]] ✅ 2026-12-29
- [x] [[Step 4 Rewrite the simulator loop|Step 4: new simulator, same output as the old one]] ✅ 2026-12-29
- [x] add a market open message ✅ 2026-12-29
- [x] [[04 Merge the buy and sell code|Merge the buy and sell code]] ✅ 2026-12-28
- [x] [[06 Fix printBook on large values|Fix printBook on large values]] ✅ 2026-12-28


## Done

**Complete**
- [x] Add the request queue to the exchange, needed before a second trader ([[Step 2 Put the exchange in front of the book|step 2]]) ✅ 2026-12-31
- [x] Forget finished orders in the exchange: `orderOwners` and `clientToOrder` keep every order that was filled, rejected or dropped as a leftover, so memory grows for the whole run (100,000 noise trader steps keep about 80,000 owners for 15 resting orders) ✅ 2026-12-30
- [x] Make a run stop exactly where asked (it runs one step too few) ✅ 2026-12-29
- [x] Remove unused code: `OrderResult`, `canMatch`, and the printing in `Trader` (or move it to a `PrintTrader`) ✅ 2026-12-29
- [x] [[08 Replace get_if chains with std visit|Replace get_if chains with std::visit]] ✅ 2026-12-25
- [x] Turn the order and trade metrics back on ✅ 2026-12-25
- [x] Get the tests compiling again ✅ 2026-12-25
- [x] Order book: limit, market, IOC, cancel, modify
- [x] Event stream
- [x] Fuzz testing, 100 million actions
- [x] Noise trader that places and cancels orders
- [x] Simulator that runs one trader
- [x] Spread noise trader prices: a random 1 to 5 above or below the mid, instead of always 5 ✅ 2026-12-29
- [x] Tests for the noise trader ✅ 2026-12-29
- [x] Tests for the exchange: two owners each get only their own messages, and only the sender hears about a reject ✅ 2026-12-29
- [x] Make `PublicQuote` and [[Event protocol]] agree: the code sends one after every action and uses 0 for an empty side ✅ 2026-12-29
- [x] Update [[Orderbook]], which still describes the old book ✅ 2026-12-29
- [x] Fix `OrderReduced` in the noise trader: it subtracts the new quantity instead of storing it ✅ 2026-12-29




%% kanban:settings
```
{"kanban-plugin":"board","list-collapse":[false,false,false,false,false,false,true,false,false]}
```
%%