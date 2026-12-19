#include "tariff.h"

namespace rental {

class DailyTariff final : public RentalTariff {
public:
    /// @brief Умножает суточную ставку на количество дней.
    qint64 price(qint64 dailyRate, int days) const override
    {
        return dailyRate * days;
    }
};

class WeeklyTariff final : public RentalTariff {
public:
    /// @brief Считает каждую полную неделю по цене шести дней, остаток по обычной ставке.
    qint64 price(qint64 dailyRate, int days) const override
    {
        const int weeks = days / 7;
        const int remainingDays = days % 7;
        return dailyRate * (weeks * 6 + remainingDays);
    }
};

/// @brief Возвращает ссылку на выбранную стратегию расчёта.
const RentalTariff &tariffFor(TariffKind kind)
{
    static const DailyTariff daily;
    static const WeeklyTariff weekly;

    switch (kind) {
    case TariffKind::Daily:
        return daily;
    case TariffKind::Weekly:
        return weekly;
    }
    throw RentalError("Неизвестный тариф.");
}

} // namespace rental
