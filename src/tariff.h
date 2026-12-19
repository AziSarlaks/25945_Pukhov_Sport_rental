#pragma once

#include "rental_types.h"

namespace rental {

/// @brief Паттерн Strategy для расчёта стоимости по разным тарифам.
class RentalTariff {
public:
    /// @brief Позволяет удалять объекты производных классов через указатель на базовый класс.
    virtual ~RentalTariff() = default;
    /// @brief Возвращает стоимость в копейках для заданных ставки и срока.
    virtual qint64 price(qint64 dailyRate, int days) const = 0;
};

const RentalTariff &tariffFor(TariffKind kind);

} // namespace rental
