#pragma once

#include <QDate>
#include <QString>

#include <stdexcept>

/// @brief Types and operations for equipment rentals.
namespace rental {

inline constexpr int maxNameLength = 100;
inline constexpr int maxCategoryLength = 60;
inline constexpr int maxPhoneLength = 40;
inline constexpr int maxRentalDays = 365;
inline constexpr qint64 maxDailyRate = 100'000'000; ///< In kopecks.

enum class TariffKind { Daily = 0, Weekly = 1 };
enum class RentalStatus { Active, Overdue, Returned };

/// @brief One physical piece of equipment.
struct Equipment {
    qint64 id = 0;
    QString name;
    QString category;
    qint64 dailyRate = 0; ///< Price per day in kopecks.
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
    QDate returnedOn; ///< An invalid date means the rental is still open.
    TariffKind tariff;
    qint64 total; ///< Price in kopecks set at checkout.

    bool isActive() const;
    RentalStatus statusOn(const QDate &today) const;
};

class RentalError final : public std::runtime_error {
public:
    explicit RentalError(const QString &message);
};

} // namespace rental
