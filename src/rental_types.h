#pragma once

#include <QDate>
#include <QString>

#include <stdexcept>

/// @brief Типы данных и операции проката.
namespace rental {

inline constexpr int maxNameLength = 100;
inline constexpr int maxCategoryLength = 60;
inline constexpr int maxPhoneLength = 40;
inline constexpr int maxRentalDays = 365;
inline constexpr qint64 maxDailyRate = 100'000'000; ///< В копейках.

enum class TariffKind { Daily = 0, Weekly = 1 };
enum class RentalStatus { Active, Overdue, Returned };

/// @brief Одна физическая единица инвентаря.
struct Equipment {
    qint64 id = 0;
    QString name;
    QString category;
    qint64 dailyRate = 0; ///< Ставка за сутки в копейках.
    bool available = true;
};

struct Client {
    qint64 id = 0;
    QString name;
    QString phone;
};

struct Rental {
    qint64 id;
    QString equipmentName;
    QString clientName;
    QDate startedOn;
    QDate dueOn;
    QDate returnedOn; ///< Незаполненная дата означает, что аренда ещё открыта.
    TariffKind tariff;
    qint64 total; ///< Стоимость в копейках на момент выдачи.

    bool isActive() const;
    RentalStatus statusOn(const QDate &today) const;
};

class RentalError final : public std::runtime_error {
public:
    explicit RentalError(const QString &message);
};

} // namespace rental
