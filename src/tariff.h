#pragma once

#include "rental_types.h"

namespace rental {

/// @brief Strategy pattern for daily and weekly prices.
class RentalTariff {
public:
    virtual ~RentalTariff() = default;
    /// @brief Returns the price in kopecks for a valid rate and period.
    virtual qint64 price(qint64 dailyRate, int days) const = 0;
};

const RentalTariff &tariffFor(TariffKind kind);

} // namespace rental
