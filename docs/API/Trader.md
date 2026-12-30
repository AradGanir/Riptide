# Trader

The base class for everything that trades. It owns the inbox and the connection to the exchange. A subclass
decides what to remember and what to do.

Describes the code as of 2026-12-29.
Code: `engine/include/riptide/trader.h`, `engine/src/trader.cpp`

The strategies themselves are in [[All traders]].

## Waking up

### `void wake()`

If the inbox is empty, nothing happens. Otherwise it reads every message and then calls `act()` once.

So a trader acts only when it has learned something, and always on the latest information. A single incoming order
can cause a long run of messages, and a market maker that reacted to each one would move its quotes several times
for that one order.

`wake()` isn't virtual, so a subclass can't replace it with a version that acts first.

### `processInbox()`

Swaps the inbox for an empty one and loops over the messages it took, passing each to `onPrivate` or `onPublic`.

The swap matters because the exchange pushes into the inbox while a request runs. If a handler sent an order
during the loop, new messages would be added to the vector being looped over, which can move it in memory. After
the swap they land in the new inbox and wait for the next wake.

## What a subclass writes

| Function | Called | Has to be written |
| --- | --- | --- |
| `act()` | Once per wake, after the whole inbox is read. Doing nothing is allowed | Yes |
| `onPrivate(message)` | For each message about the trader's own orders | No, ignores it by default |
| `onPublic(message)` | For each message about the market | No, ignores it by default |

The two handlers update what the trader remembers, such as its open orders or the mid. `act()` uses that to
decide.

Orders and shares should come only from private messages and prices only from public ones. A trader's own fill
appears in both, so counting both would count it twice.

## What a subclass can do

| Function | Effect |
| --- | --- |
| `placeOrder(side, type, price, quantity)` | Sends an order and returns the number it was given |
| `cancelOrder(clientId)` | Cancels one of its orders |
| `modify(clientId, newPrice, newQuantity)` | Changes one of its orders. `newQuantity` is what should be left from now on |

The returned number doesn't mean the order was accepted. The result, including a reject, arrives in the inbox and is
read on the next wake. If `act()` sends two orders, both run before the trader reads the result of either.

These wrappers fill in the trader's number, so a subclass never handles it and has no reason to call the exchange
itself. The exchange reference and the number are both private to `Trader`, and nothing gives access to the book. The counter behind the order numbers is
private as well, so numbers are never skipped or repeated. It starts at 1.

## Creating one

The constructor takes the exchange and registers the inbox with it. In the class, `inbox` is declared before
`traderNumber` because members are created in the order they are declared, and registering needs an inbox that
already exists.

Traders can't be copied. The exchange holds a pointer to the inbox, and a copy's inbox would never receive
anything.
