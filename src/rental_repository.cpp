#include "rental_repository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

#include <initializer_list>

namespace rental {

/// @brief Преобразует ошибку SQLite в исключение RentalError.
static RentalError databaseError(const QSqlError &error)
{
    return RentalError(QStringLiteral("Ошибка SQLite. %1").arg(error.text()));
}

/// @brief Подготавливает SQL-запрос, привязывает параметры и выполняет его.
static QSqlQuery runQuery(const QSqlDatabase &database, const QString &sql,
                          std::initializer_list<QVariant> values = {})
{
    QSqlQuery query(database);
    if (!query.prepare(sql)) {
        throw databaseError(query.lastError());
    }
    for (const auto &value : values) {
        query.addBindValue(value);
    }
    if (!query.exec()) {
        throw databaseError(query.lastError());
    }
    return query;
}

/// @brief Проверяет, возникла ли ошибка при чтении результата запроса.
static void checkRead(const QSqlQuery &query)
{
    if (query.lastError().isValid()) {
        throw databaseError(query.lastError());
    }
}

/// @brief Открывает указанную базу SQLite и подготавливает таблицы.
RentalRepository::RentalRepository(const QString &databasePath)
    : connectionName_(QUuid::createUuid().toString(QUuid::WithoutBraces)),
      database_(QSqlDatabase::addDatabase("QSQLITE", connectionName_))
{
    database_.setConnectOptions("QSQLITE_BUSY_TIMEOUT=3000");
    database_.setDatabaseName(databasePath);
    try {
        if (!database_.open()) {
            throw databaseError(database_.lastError());
        }
        initialize();
    } catch (...) {
        closeConnection();
        throw;
    }
}

/// @brief Закрывает соединение при уничтожении репозитория.
RentalRepository::~RentalRepository()
{
    closeConnection();
}

/// @brief Освобождает соединение и удаляет его из списка соединений Qt.
void RentalRepository::closeConnection()
{
    database_.close();
    database_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connectionName_);
}

/// @brief Включает внешние ключи и в одной транзакции создаёт таблицы и индекс.
void RentalRepository::initialize()
{
    runQuery(database_, QStringLiteral("PRAGMA foreign_keys = ON"));

    if (!database_.transaction()) {
        throw databaseError(database_.lastError());
    }
    try {
        runQuery(database_, QStringLiteral(R"sql(
            CREATE TABLE IF NOT EXISTS equipment (
                id INTEGER PRIMARY KEY,
                name TEXT NOT NULL CHECK (length(trim(name)) > 0),
                category TEXT NOT NULL CHECK (length(trim(category)) > 0),
                daily_rate INTEGER NOT NULL CHECK (daily_rate BETWEEN 1 AND %1)
            )
        )sql").arg(maxDailyRate));
        runQuery(database_, QStringLiteral(R"sql(
            CREATE TABLE IF NOT EXISTS clients (
                id INTEGER PRIMARY KEY,
                name TEXT NOT NULL CHECK (length(trim(name)) > 0),
                phone TEXT NOT NULL CHECK (length(trim(phone)) > 0)
            )
        )sql"));
        runQuery(database_, QStringLiteral(R"sql(
            CREATE TABLE IF NOT EXISTS rentals (
                id INTEGER PRIMARY KEY,
                equipment_id INTEGER NOT NULL REFERENCES equipment(id),
                client_id INTEGER NOT NULL REFERENCES clients(id),
                started_on TEXT NOT NULL,
                due_on TEXT NOT NULL CHECK (due_on > started_on),
                returned_on TEXT CHECK (returned_on >= started_on),
                tariff INTEGER NOT NULL CHECK (tariff IN (0, 1)),
                total INTEGER NOT NULL CHECK (total > 0)
            )
        )sql"));
        // У одной вещи может быть только одна открытая аренда.
        runQuery(database_, QStringLiteral(R"sql(
            CREATE UNIQUE INDEX IF NOT EXISTS one_active_rental_per_item
            ON rentals (equipment_id) WHERE returned_on IS NULL
        )sql"));
        if (!database_.commit()) {
            throw databaseError(database_.lastError());
        }
    } catch (...) {
        database_.rollback();
        throw;
    }
}

/// @brief Читает инвентарь и определяет доступность по открытым арендам.
QList<Equipment> RentalRepository::equipment() const
{
    auto query = runQuery(database_, QStringLiteral(R"sql(
        SELECT e.id, e.name, e.category, e.daily_rate, r.id IS NULL
        FROM equipment AS e
        LEFT JOIN rentals AS r ON r.equipment_id = e.id AND r.returned_on IS NULL
        ORDER BY e.id
    )sql"));

    QList<Equipment> items;
    while (query.next()) {
        items.append(Equipment{query.value(0).toLongLong(), query.value(1).toString(),
                               query.value(2).toString(), query.value(3).toLongLong(),
                               query.value(4).toBool()});
    }
    checkRead(query);
    return items;
}

/// @brief Загружает карточки клиентов.
QList<Client> RentalRepository::clients() const
{
    auto query = runQuery(database_, QStringLiteral("SELECT id, name, phone FROM clients ORDER BY id"));

    QList<Client> clients;
    while (query.next()) {
        clients.append(Client{query.value(0).toLongLong(), query.value(1).toString(),
                              query.value(2).toString()});
    }
    checkRead(query);
    return clients;
}

/// @brief Загружает аренды вместе с названием вещи и именем клиента.
QList<Rental> RentalRepository::rentals() const
{
    auto query = runQuery(database_, QStringLiteral(R"sql(
        SELECT r.id, e.name, c.name, r.started_on, r.due_on, r.returned_on, r.tariff, r.total
        FROM rentals AS r
        JOIN equipment AS e ON e.id = r.equipment_id
        JOIN clients AS c ON c.id = r.client_id
        ORDER BY r.id DESC
    )sql"));

    QList<Rental> rentals;
    while (query.next()) {
        rentals.append(Rental{query.value(0).toLongLong(), query.value(1).toString(),
                              query.value(2).toString(), query.value(3).toDate(),
                              query.value(4).toDate(), query.value(5).toDate(),
                              static_cast<TariffKind>(query.value(6).toInt()),
                              query.value(7).toLongLong()});
    }
    checkRead(query);
    return rentals;
}

/// @brief Создаёт карточку при id == 0 или обновляет существующую.
qint64 RentalRepository::saveEquipment(const Equipment &item)
{
    if (item.id == 0) {
        auto query = runQuery(database_,
                             QStringLiteral("INSERT INTO equipment (name, category, daily_rate) VALUES (?, ?, ?)"),
                             {item.name, item.category, item.dailyRate});
        return query.lastInsertId().toLongLong();
    }

    auto query = runQuery(database_,
                         QStringLiteral("UPDATE equipment SET name = ?, category = ?, daily_rate = ? WHERE id = ?"),
                         {item.name, item.category, item.dailyRate, item.id});
    if (query.numRowsAffected() == 0) {
        throw RentalError("Инвентарь не найден.");
    }
    return item.id;
}

/// @brief Добавляет нового клиента или обновляет его карточку по id.
qint64 RentalRepository::saveClient(const Client &client)
{
    if (client.id == 0) {
        auto query = runQuery(database_, QStringLiteral("INSERT INTO clients (name, phone) VALUES (?, ?)"),
                             {client.name, client.phone});
        return query.lastInsertId().toLongLong();
    }

    auto query = runQuery(database_, QStringLiteral("UPDATE clients SET name = ?, phone = ? WHERE id = ?"),
                         {client.name, client.phone, client.id});
    if (query.numRowsAffected() == 0) {
        throw RentalError("Клиент не найден.");
    }
    return client.id;
}

// Добавляем аренду одним SQL-запросом с проверкой клиента, ставки и доступности.
qint64 RentalRepository::openRental(const Equipment &item, qint64 clientId, const QDate &startedOn,
                                    const QDate &dueOn, TariffKind tariff, qint64 total)
{
    auto query = runQuery(database_, QStringLiteral(R"sql(
        INSERT INTO rentals (equipment_id, client_id, started_on, due_on, tariff, total)
        SELECT e.id, c.id, ?, ?, ?, ?
        FROM equipment AS e
        JOIN clients AS c ON c.id = ?
        WHERE e.id = ? AND e.daily_rate = ?
          AND NOT EXISTS (
              SELECT 1 FROM rentals WHERE equipment_id = e.id AND returned_on IS NULL
          )
    )sql"), {startedOn.toString(Qt::ISODate), dueOn.toString(Qt::ISODate),
             static_cast<int>(tariff), total, clientId, item.id, item.dailyRate});

    if (query.numRowsAffected() == 0) {
        throw RentalError("Инвентарь занят, ставка изменилась или карточка не найдена. "
                          "Закройте окно выдачи и обновите списки.");
    }
    return query.lastInsertId().toLongLong();
}

/// @brief Записывает дату возврата для существующей активной аренды.
void RentalRepository::closeRental(qint64 rentalId, const QDate &returnedOn)
{
    const QString date = returnedOn.toString(Qt::ISODate);
    auto query = runQuery(database_, QStringLiteral(R"sql(
        UPDATE rentals SET returned_on = ?
        WHERE id = ? AND returned_on IS NULL AND started_on <= ?
    )sql"), {date, rentalId, date});

    if (query.numRowsAffected() == 0) {
        throw RentalError("Аренда уже закрыта, не найдена или началась позже даты возврата.");
    }
}

} // namespace rental
