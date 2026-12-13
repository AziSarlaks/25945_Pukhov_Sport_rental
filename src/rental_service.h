#pragma once

#include "rental_types.h"

#include <QList>

namespace rental {

class RentalRepository;

/// @brief Checks equipment and client details and applies the rental rules.
class RentalService {
public:
    explicit RentalService(RentalRepository &repository);

    QList<Equipment> equipment() const;
    QList<Client> clients() const;
    QList<Rental> rentals() const;

    qint64 saveEquipment(Equipment item);
    qint64 saveClient(Client client);

    /// @brief Calculates the price in kopecks before a rental is opened.
    static qint64 quote(qint64 dailyRate, int days, TariffKind tariff);
    qint64 issueRental(const Equipment &item, qint64 clientId, const QDate &startedOn,
                       int days, TariffKind tariff);
    void returnRental(qint64 rentalId, const QDate &returnedOn);

private:
    RentalRepository &repository_;
};

} // namespace rental
