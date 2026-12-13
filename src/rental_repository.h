#pragma once

#include "rental_types.h"

#include <QList>
#include <QSqlDatabase>

namespace rental {

/// @brief Repository pattern for storing and reading rental data in SQLite.
class RentalRepository {
public:
    explicit RentalRepository(const QString &databasePath);
    ~RentalRepository();

    RentalRepository(const RentalRepository &) = delete;
    RentalRepository &operator=(const RentalRepository &) = delete;

    QList<Equipment> equipment() const;
    QList<Client> clients() const;
    QList<Rental> rentals() const;

    qint64 saveEquipment(const Equipment &item);
    qint64 saveClient(const Client &client);

    /// @brief Opens a rental if the item is available and the rate still matches.
    qint64 openRental(const Equipment &item, qint64 clientId, const QDate &startedOn,
                      const QDate &dueOn, TariffKind tariff, qint64 total);
    void closeRental(qint64 rentalId, const QDate &returnedOn);

private:
    void initialize();
    void closeConnection();

    QString connectionName_;
    QSqlDatabase database_;
};

} // namespace rental
