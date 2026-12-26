# Orderbook

A single-instrument limit order book. It matches incoming orders by price, then by arrival time, and
stores whatever is left of limit orders.

## Example
```CPP
OrderBook book;
Order ask{1, Side::Sell},
OrderBook book;
Order ask{1, Side::Sell, OrderType::Limit, 100, 10, 10};
Order bid{2, Side::Buy,  OrderType::Limit, 105, 15, 15};

book.addOrder(ask);                // rests, no trades
auto result = book.addOrder(bid);  // one trade: 10 @ 100
// bid.remainingQuantity == 5, and those 5 now rest at 105
```

- Best price trades first. At equal prices, trades the oldest first.
- Trades happen at the **resting** order price, not incoming.
- A partially filled resting order maintains its spot in the queue
- Market orders never rest, they fill and drop
- Rejected orders do not mess with book order

## API

### `OrderResult<Trades> addOrder(const Order& order)`
### `OrderResult<bool> cancelOrder(OrderId orderId)`
### `OrderResult<bool> modifyOrder(OrderId orderId, Price price, Quantity quantity)`

