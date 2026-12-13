#include "rental_types.h"

namespace rental {

bool Rental::isActive() const
{
    return !returnedOn.isValid();
}

RentalStatus Rental::statusOn(const QDate &today) const
{
    if (!isActive()) {
        return RentalStatus::Returned;
    }
    return today > dueOn ? RentalStatus::Overdue : RentalStatus::Active;
}

RentalError::RentalError(const QString &message)
    : std::runtime_error(message.toStdString())
{
}

} // namespace rental
