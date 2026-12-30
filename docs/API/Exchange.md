# Exchange

The only way for a trader to reach the book. It takes requests in, remembers who owns each order, and turns the
book's events into messages.

Describes the code as of 2026-12-29.
Code: `engine/include/riptide/exchange.h`, `engine/src/exchange.cpp`

It is its own class, separate from the simulator, so that routing can be tested without running a simulation.
What each message contains and when it is sent is in [[Event protocol]].

## Joining

### `TraderNumber registerTrader(std::vector<Message>& inbox)`

Stores a pointer to the trader's inbox and returns the trader's number, counting from 0. The [[Trader]]
constructor calls this, so every trader is registered from the moment it exists.

From then on the exchange pushes messages into that inbox. A trader never asks for anything. Since the exchange
holds a pointer, the inbox can't move, which is why a trader can't be copied. There is no way to unregister, so
a trader has to stay alive for as long as the exchange is publishing.

### `void marketOpen()`

Sends every registered trader a `PublicQuote` with both sides empty. Traders act only when they have messages,
so without this first one nobody would ever start.

## Requests

These are called through the wrappers in `Trader`, which fill in the trader's number.

| Function | What it does |
| --- | --- |
| `placeOrder(OrderRequest&, trader)` | Hands out the next `OrderId`, records the owner, and adds the order to the book |
| `cancelOrder(clientId, trader)` | Finds the `OrderId`, cancels it in the book, and forgets the order |
| `modifyOrder(clientId, newPrice, newQuantity, trader)` | Finds the `OrderId` and modifies it in the book |

An `OrderRequest` is what a trader knows about its order: its own number, the side, type, price and quantity. The
price is optional. If it is missing the book gets 0, which a market order ignores and any other order is
rejected for.

None of them returns a result. If the book gives an error, the sender gets an `ActionRejected` in its inbox like
any other message, and no other trader is told why. `cancelOrder` and `modifyOrder` also send one if the exchange has
no record of the number. In that case they stop there, without asking the book or publishing a quote.

A request runs immediately, inside the trader's call.

## Who owns what

The book knows orders by `OrderId`, and traders use their own `ClientOrderId`. [[Event protocol#Order numbers]]
explains why there are two. The exchange keeps a map for each direction:

| Map | Used for |
| --- | --- |
| `clientToOrder` | From a trader and its number to the `OrderId`, when a cancel or modify comes in |
| `orderOwners` | From an `OrderId` to the trader and its number, when an event goes out |

A cancel or modify is looked up only among the sender's own orders, so a trader can't touch someone else's.

A cancel removes the order from both maps, after its messages are sent, because sending `OrderCancelled` needs
the owner. A fill, a reject or a dropped leftover doesn't remove anything. Cancelling an order that has already
been filled therefore still finds its `OrderId`, and it is the book that answers `IdNotFound`.

## Publishing

### `void publishEvents()`

Takes the book's events and goes through them in order. For each one it calls the [[Tracker]] with the raw event,
then pushes the private messages, then the public one. At the end it reads the best prices from the book and
sends every trader a `PublicQuote`.

It uses `std::visit` on the event with one function for each type, so an event type that nobody handles fails to
compile.

A modify that moves an order is the one case where a message doesn't match a single event. The book writes a
cancel and then an accept, but the owner should hear one thing. When `publishEvents` sees a cancel with the reason
`OrderModification` it sends nothing and sets `nextIsReplacement`. The next accept is then sent as
`OrderReplaced` instead of `OrderAccepted`.

## The tracker

The exchange owns the [[Tracker]], because the exchange is where the raw events and the book are both available.
`sampleMetrics(step)` lets the tracker read the book, and `printMetrics()` and `printBook()` pass straight
through. The simulator calls all three.
