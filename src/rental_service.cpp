#include "rental_service.h"

#include "rental_repository.h"
#include "tariff.h"

#include <QRegularExpression>

#include <algorithm>

namespace rental {

/// @brief Проверяет допустимый диапазон суточной ставки в копейках.
static void checkDailyRate(qint64 dailyRate)
{
    if (dailyRate < 1 || dailyRate > maxDailyRate) {
        throw RentalError("Ставка за сутки должна быть от 0,01 до 1 000 000 ₽.");
    }
}

/// @brief Сохраняет ссылку на репозиторий.
RentalService::RentalService(RentalRepository &repository)
    : repository_(repository)
{
}

/// @brief Получает список инвентаря из репозитория.
QList<Equipment> RentalService::equipment() const
{
    return repository_.equipment();
}

/// @brief Получает список клиентов из репозитория.
QList<Client> RentalService::clients() const
{
    return repository_.clients();
}

/// @brief Получает список аренд из репозитория.
QList<Rental> RentalService::rentals() const
{
    return repository_.rentals();
}

/// @brief Проверяет карточку инвентаря перед сохранением.
qint64 RentalService::saveEquipment(Equipment item)
{
    item.name = item.name.trimmed();
    item.category = item.category.trimmed();
    if (item.name.isEmpty() || item.name.size() > maxNameLength) {
        throw RentalError("Введите название длиной от 1 до 100 символов.");
    }
    if (item.category.isEmpty() || item.category.size() > maxCategoryLength) {
        throw RentalError("Введите категорию длиной от 1 до 60 символов.");
    }
    checkDailyRate(item.dailyRate);
    return repository_.saveEquipment(item);
}

/// @brief Проверяет имя и формат телефона перед сохранением клиента.
qint64 RentalService::saveClient(Client client)
{
    client.name = client.name.trimmed();
    client.phone = client.phone.trimmed();
    if (client.name.isEmpty() || client.name.size() > maxNameLength) {
        throw RentalError("Введите имя длиной от 1 до 100 символов.");
    }

    static const QRegularExpression phoneFormat(QStringLiteral(R"(^\+?[0-9 ()-]+$)"));
    const auto digits = std::count_if(client.phone.cbegin(), client.phone.cend(),
                                      [](QChar symbol) { return symbol.isDigit(); });
    if (client.phone.size() > maxPhoneLength || digits < 5 || digits > 20
        || !phoneFormat.match(client.phone).hasMatch()) {
        throw RentalError("Укажите телефон с 5–20 цифрами. Можно использовать +, пробелы, скобки и дефисы.");
    }
    return repository_.saveClient(client);
}

// Проверяем ставку и срок, затем вызываем выбранную стратегию расчёта.
qint64 RentalService::quote(qint64 dailyRate, int days, TariffKind tariff)
{
    checkDailyRate(dailyRate);
    if (days < 1 || days > maxRentalDays) {
        throw RentalError("Укажите срок от 1 до 365 дней.");
    }
    return tariffFor(tariff).price(dailyRate, days);
}

/// @brief Рассчитывает стоимость и дату возврата, затем оформляет аренду.
qint64 RentalService::issueRental(const Equipment &item, qint64 clientId, const QDate &startedOn,
                                  int days, TariffKind tariff)
{
    const qint64 total = quote(item.dailyRate, days, tariff);
    const QDate dueOn = startedOn.addDays(days);
    if (startedOn.toString(Qt::ISODate).isEmpty() || dueOn.toString(Qt::ISODate).isEmpty()) {
        throw RentalError("Некорректная дата выдачи или окончания аренды.");
    }
    return repository_.openRental(item, clientId, startedOn, dueOn, tariff, total);
}

/// @brief Проверяет дату возврата и закрывает аренду через репозиторий.
void RentalService::returnRental(qint64 rentalId, const QDate &returnedOn)
{
    if (returnedOn.toString(Qt::ISODate).isEmpty()) {
        throw RentalError("Некорректная дата возврата.");
    }
    repository_.closeRental(rentalId, returnedOn);
}

} // namespace rental
