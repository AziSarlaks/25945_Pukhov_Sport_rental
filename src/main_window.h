#pragma once

#include "rental_types.h"

#include <QList>
#include <QMainWindow>

class QCheckBox;
class QTableWidget;

namespace rental {

class RentalService;

class MainWindow final : public QMainWindow {
public:
    explicit MainWindow(RentalService &service, QWidget *parent = nullptr);

private:
    void reloadTables();
    void refresh(const QString &message);
    void filterRentals();
    void editEquipment(const Equipment &item);
    void editClient(const Client &client);
    void issueRental();
    void returnRental(const Rental &rental);

    RentalService &service_;
    QList<Equipment> equipment_;
    QList<Client> clients_;
    QList<Rental> rentals_;

    QTableWidget *equipmentTable_;
    QTableWidget *clientsTable_;
    QTableWidget *rentalsTable_;
    QCheckBox *activeOnly_;
};

} // namespace rental
