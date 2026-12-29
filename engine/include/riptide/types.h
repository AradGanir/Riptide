//
// Created by Arad Ganir on 12/26/26.
//

#ifndef RIPTIDE_TYPES_H
#define RIPTIDE_TYPES_H

#include <cstdint>
#include <string>
#include <optional>

using Price = std::int64_t;
using Quantity = std::uint64_t;
using OrderId = std::uint64_t;

using TimeStep = std::uint64_t;

enum class Side {
    Buy,
    Sell
};

enum class OrderType {
    Limit, // Rests if not filled immediately
    Market, // Fills immediately at best available price for quantity given
    IOC, // Given a price, tries to fill as much as possible then cancels remaining
};

inline std::string to_string(const OrderType orderType) {
    switch (orderType) {
        case OrderType::Limit:
            return "Limit";
        case OrderType::Market:
            return "Market";
        case OrderType::IOC:
            return "IOC";
    }
    return "Unknown";
}



struct Order {
    OrderId id{};
    Side side{};
    OrderType type{};
    Price price{};
    Quantity initialQuantity{};
    Quantity remainingQuantity = initialQuantity;

    void Fill(const Quantity quantity) {
        remainingQuantity -= quantity;
    }
};

enum class OrderError {
    DuplicateId,
    IdNotFound,
    PriceInvalid,
    QuantityInvalid,
};

template<typename T>
struct OrderResult {
    T value;
    std::optional<OrderError> error;

    bool ok() const { return !error.has_value(); }
};

enum class CancellationReason {
    UserCancelled,
    LeftoverOrder,
    OrderModification,
};


inline std::string to_string(const CancellationReason cancellationReason) {
    switch (cancellationReason) {
        case CancellationReason::UserCancelled:
            return "UserCancelled";
        case CancellationReason::LeftoverOrder:
            return "LeftoverOrder";
        case CancellationReason::OrderModification:
            return "OrderModification";
    }
    return "Unknown";
}

inline std::string to_string(const OrderError error) {
    switch (error) {
        case OrderError::DuplicateId:
            return "DuplicateId";
        case OrderError::IdNotFound:
            return "IdNotFound";
        case OrderError::PriceInvalid:
            return "PriceInvalid";
        case OrderError::QuantityInvalid:
            return "QuantityInvalid";
    }
    return "Unknown";
}
#endif //RIPTIDE_TYPES_H
