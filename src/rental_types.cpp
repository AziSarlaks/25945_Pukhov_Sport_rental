#include "rental_types.h"

namespace rental {

/// @brief Проверяет, что дата возврата ещё не заполнена.
bool Rental::isActive() const
{
    return !returnedOn.isValid();
}

/// @brief Определяет статус аренды на указанную дату.
RentalStatus Rental::statusOn(const QDate &today) const
{
    if (!isActive()) {
        return RentalStatus::Returned;
    }
    return today > dueOn ? RentalStatus::Overdue : RentalStatus::Active;
}

/// @brief Передаёт текст ошибки базовому классу std::runtime_error.
RentalError::RentalError(const QString &message)
    : std::runtime_error(message.toStdString())
{
}

} // namespace rental
