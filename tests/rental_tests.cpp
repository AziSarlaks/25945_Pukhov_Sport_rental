#include "rental_repository.h"
#include "rental_service.h"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <gtest/gtest.h>

using rental::RentalError;
using rental::RentalRepository;
using rental::RentalService;
using rental::RentalStatus;
using rental::TariffKind;
using rental::maxDailyRate;
using rental::maxRentalDays;

struct Store {
    // Создаёт репозиторий и сервис. По умолчанию база находится в памяти.
    explicit Store(const QString &path = ":memory:")
        : repository(path), service(repository)
    {
    }

    RentalRepository repository;
    RentalService service;
};

class RentalTests : public testing::Test {
protected:
    Store store;
};

// Проверяем расчёты обоих тарифов, включая крайние значения.
TEST(TariffTests, CalculatesBothTariffs)
{
    EXPECT_EQ(RentalService::quote(12'550, 8, TariffKind::Daily), 100'400);
    EXPECT_EQ(RentalService::quote(12'550, 6, TariffKind::Weekly), 75'300);
    EXPECT_EQ(RentalService::quote(12'550, 7, TariffKind::Weekly), 75'300);
    EXPECT_EQ(RentalService::quote(12'550, 10, TariffKind::Weekly), 112'950);
    EXPECT_EQ(RentalService::quote(12'550, 14, TariffKind::Weekly), 150'600);
    EXPECT_EQ(RentalService::quote(1, 1, TariffKind::Daily), 1);
    EXPECT_EQ(RentalService::quote(maxDailyRate, maxRentalDays, TariffKind::Daily), 36'500'000'000LL);
}

// Проверяем недопустимые ставки, сроки и неизвестный тариф.
TEST(TariffTests, ChecksPriceAndDays)
{
    EXPECT_THROW(RentalService::quote(0, 1, TariffKind::Daily), RentalError);
    EXPECT_THROW(RentalService::quote(maxDailyRate + 1, 1, TariffKind::Daily), RentalError);
    EXPECT_THROW(RentalService::quote(100, 0, TariffKind::Daily), RentalError);
    EXPECT_THROW(RentalService::quote(100, maxRentalDays + 1, TariffKind::Weekly), RentalError);
    EXPECT_THROW(RentalService::quote(100, 1, static_cast<TariffKind>(2)), RentalError);
}

// Проверяем добавление и редактирование карточек, удаление пробелов по краям полей.
TEST_F(RentalTests, SavesAndEditsCards)
{
    auto &service = store.service;
    const auto itemId = service.saveEquipment({0, "  Лыжи O'Neill  ", "  Зимний спорт  ", 12'550});
    const auto clientId = service.saveClient({0, "  Анна Петрова  ", "  +7 (900) 000-00-00  "});

    ASSERT_EQ(service.equipment().size(), 1);
    const auto item = service.equipment().first();
    ASSERT_EQ(item.id, itemId);
    ASSERT_EQ(item.name, QStringLiteral("Лыжи O'Neill"));
    ASSERT_EQ(item.category, QStringLiteral("Зимний спорт"));
    ASSERT_EQ(item.dailyRate, 12'550);
    ASSERT_TRUE(item.available);

    ASSERT_EQ(service.clients().size(), 1);
    ASSERT_EQ(service.clients().first().name, QStringLiteral("Анна Петрова"));
    ASSERT_EQ(service.clients().first().phone, QStringLiteral("+7 (900) 000-00-00"));

    ASSERT_EQ(service.saveEquipment({itemId, "Беговые лыжи", "Лыжи", 15'075}), itemId);
    ASSERT_EQ(service.saveClient({clientId, "Анна Петрова", "123-45"}), clientId);

    ASSERT_EQ(service.equipment().size(), 1);
    ASSERT_EQ(service.equipment().first().name, QStringLiteral("Беговые лыжи"));
    ASSERT_EQ(service.equipment().first().category, QStringLiteral("Лыжи"));
    ASSERT_EQ(service.equipment().first().dailyRate, 15'075);
    ASSERT_EQ(service.clients().size(), 1);
    ASSERT_EQ(service.clients().first().id, clientId);
    ASSERT_EQ(service.clients().first().phone, QStringLiteral("123-45"));
}

// Проверяем, что карточки с ошибками не сохраняются.
TEST_F(RentalTests, RejectsInvalidCards)
{
    auto &service = store.service;
    ASSERT_THROW(service.saveEquipment({0, " ", "Лыжи", 100}), RentalError);
    ASSERT_THROW(service.saveEquipment({0, QString(101, u'А'), "Лыжи", 100}), RentalError);
    ASSERT_THROW(service.saveEquipment({0, "Лыжи", " ", 100}), RentalError);
    ASSERT_THROW(service.saveEquipment({0, "Лыжи", QString(61, u'Я'), 100}), RentalError);
    ASSERT_THROW(service.saveEquipment({0, "Лыжи", "Зима", 0}), RentalError);
    ASSERT_THROW(service.saveEquipment({42, "Лыжи", "Зима", 100}), RentalError);

    ASSERT_THROW(service.saveClient({0, "  ", "12345"}), RentalError);
    ASSERT_THROW(service.saveClient({0, QString(101, u'Я'), "12345"}), RentalError);
    ASSERT_THROW(service.saveClient({0, "Анна", ""}), RentalError);
    ASSERT_THROW(service.saveClient({0, "Анна", "1234"}), RentalError);
    ASSERT_THROW(service.saveClient({0, "Анна", "12345a"}), RentalError);
    ASSERT_THROW(service.saveClient({0, "Анна", QString(21, '1')}), RentalError);
    ASSERT_THROW(service.saveClient({0, "Анна", QString(40, '-') + "12345"}), RentalError);
    ASSERT_THROW(service.saveClient({42, "Анна", "12345"}), RentalError);

    ASSERT_TRUE(service.equipment().isEmpty());
    ASSERT_TRUE(service.clients().isEmpty());
}

// Проверяем выдачу, просрочку, возврат и повторную выдачу.
TEST_F(RentalTests, IssuesReturnsAndRentsAgain)
{
    auto &service = store.service;
    service.saveEquipment({0, "Сноуборд", "Зимний спорт", 50'025});
    const auto clientId = service.saveClient({0, "Анна", "12345"});
    const auto item = service.equipment().first();
    const QDate startedOn(2025, 12, 28);
    const auto rentalId = service.issueRental(item, clientId, startedOn, 7, TariffKind::Weekly);

    ASSERT_TRUE(!service.equipment().first().available);
    ASSERT_EQ(service.rentals().size(), 1);
    const auto rental = service.rentals().first();
    ASSERT_EQ(rental.id, rentalId);
    ASSERT_EQ(rental.equipmentName, QStringLiteral("Сноуборд"));
    ASSERT_EQ(rental.clientName, QStringLiteral("Анна"));
    ASSERT_EQ(rental.startedOn, startedOn);
    ASSERT_EQ(rental.dueOn, QDate(2026, 1, 4));
    ASSERT_EQ(rental.tariff, TariffKind::Weekly);
    ASSERT_EQ(rental.total, 300'150);
    ASSERT_EQ(rental.statusOn(rental.dueOn), RentalStatus::Active);
    ASSERT_EQ(rental.statusOn(rental.dueOn.addDays(1)), RentalStatus::Overdue);

    service.returnRental(rentalId, QDate(2026, 1, 6));
    ASSERT_TRUE(service.equipment().first().available);
    const auto returned = service.rentals().first();
    ASSERT_EQ(returned.returnedOn, QDate(2026, 1, 6));
    ASSERT_EQ(returned.statusOn(QDate(2026, 1, 7)), RentalStatus::Returned);
    ASSERT_EQ(returned.total, rental.total);

    const auto newRentalId = service.issueRental(item, clientId, QDate(2026, 1, 6), 1, TariffKind::Daily);
    ASSERT_EQ(service.rentals().size(), 2);
    ASSERT_EQ(service.rentals().first().id, newRentalId);
    ASSERT_EQ(service.rentals().last().id, rentalId);
}

// Проверяем некорректные даты и повторный возврат.
TEST_F(RentalTests, ChecksRentalDates)
{
    auto &service = store.service;
    service.saveEquipment({0, "Самокат", "Город", 15'000});
    const auto clientId = service.saveClient({0, "Олег", "12345"});
    const auto item = service.equipment().first();

    ASSERT_THROW(service.issueRental(item, clientId, QDate(), 2, TariffKind::Daily),
                              RentalError);
    ASSERT_THROW(service.issueRental(item, clientId, QDate(9999, 12, 31), 2, TariffKind::Daily),
                              RentalError);
    ASSERT_THROW(service.issueRental(item, clientId + 1, QDate(2026, 5, 1), 2, TariffKind::Daily),
                              RentalError);
    ASSERT_TRUE(service.rentals().isEmpty());

    const QDate start(2026, 5, 1);
    const auto rentalId = service.issueRental(item, clientId, start, 2, TariffKind::Daily);
    ASSERT_THROW(service.returnRental(rentalId, QDate()), RentalError);
    ASSERT_THROW(service.returnRental(rentalId, start.addDays(-1)), RentalError);
    ASSERT_THROW(service.returnRental(rentalId + 1, start), RentalError);
    ASSERT_TRUE(service.rentals().first().isActive());

    service.returnRental(rentalId, start);
    ASSERT_THROW(service.returnRental(rentalId, start.addDays(1)), RentalError);
    ASSERT_EQ(service.rentals().first().returnedOn, start);
}

// Проверяем запрет двойной выдачи через два соединения с одной базой.
TEST(RentalDatabaseTests, RefusesStaleAvailabilityAcrossConnections)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = directory.filePath("rental.sqlite");
    Store first(path);
    first.service.saveEquipment({0, "Мяч", "Футбол", 10'000});
    const auto clientId = first.service.saveClient({0, "Анна", "12345"});

    Store second(path);
    const auto firstView = first.service.equipment().first();
    const auto secondView = second.service.equipment().first();
    ASSERT_TRUE(firstView.available);
    ASSERT_TRUE(secondView.available);

    const QDate date(2026, 5, 1);
    first.service.issueRental(firstView, clientId, date, 1, TariffKind::Daily);
    ASSERT_THROW(second.service.issueRental(secondView, clientId, date, 1, TariffKind::Daily),
                              RentalError);
    ASSERT_EQ(second.service.rentals().size(), 1);
    ASSERT_TRUE(!second.service.equipment().first().available);
}

// Проверяем отказ при изменившейся ставке и сохранение суммы аренды.
TEST_F(RentalTests, RefusesStalePrice)
{
    auto &service = store.service;
    const auto itemId = service.saveEquipment({0, "Коньки", "Зима", 25'000});
    const auto clientId = service.saveClient({0, "Олег", "12345"});
    const auto oldItem = service.equipment().first();
    const QDate today(2026, 5, 1);

    service.saveEquipment({itemId, "Коньки", "Зима", 30'000});
    ASSERT_THROW(service.issueRental(oldItem, clientId, today, 3, TariffKind::Daily), RentalError);
    ASSERT_TRUE(service.rentals().isEmpty());

    service.issueRental(service.equipment().first(), clientId, today, 3, TariffKind::Daily);
    service.saveEquipment({itemId, "Коньки", "Зима", 35'000});
    ASSERT_EQ(service.rentals().first().total, 90'000);
}

// Проверяем сохранение истории и доступности после повторного открытия базы.
TEST(RentalDatabaseTests, KeepsHistoryAfterReopening)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const QString path = directory.filePath("rental.sqlite");
    const QDate startedOn(2026, 5, 1);
    qint64 rentalId = 0;
    {
        Store first(path);
        first.service.saveEquipment({0, "Велосипед", "Велоспорт", 25'000});
        const auto clientId = first.service.saveClient({0, "Анна", "12345"});
        rentalId = first.service.issueRental(first.service.equipment().first(), clientId, startedOn,
                                             2, TariffKind::Daily);
    }
    {
        Store second(path);
        ASSERT_EQ(second.service.clients().size(), 1);
        ASSERT_EQ(second.service.rentals().size(), 1);
        ASSERT_EQ(second.service.rentals().first().id, rentalId);
        ASSERT_TRUE(!second.service.equipment().first().available);
        second.service.returnRental(rentalId, startedOn.addDays(1));
    }

    Store third(path);
    ASSERT_TRUE(third.service.equipment().first().available);
    ASSERT_EQ(third.service.rentals().first().returnedOn, startedOn.addDays(1));
    ASSERT_EQ(third.service.rentals().first().total, 50'000);
}

// Проверяем обработку ошибок открытия базы и создания схемы.
TEST(RentalDatabaseTests, ReportsOpenAndSchemaErrors)
{
    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const auto connections = QSqlDatabase::connectionNames();

    ASSERT_THROW(Store(directory.filePath("missing/rental.sqlite")), RentalError);
    ASSERT_EQ(QSqlDatabase::connectionNames(), connections);

    const QString path = directory.filePath("broken.sqlite");
    QFile broken(path);
    ASSERT_TRUE(broken.open(QIODevice::WriteOnly));
    ASSERT_TRUE(broken.write("this is not an SQLite database") > 0);
    broken.close();
    ASSERT_THROW(Store{path}, RentalError);
    ASSERT_EQ(QSqlDatabase::connectionNames(), connections);
}

// Запускает GoogleTest вместе с QCoreApplication.
int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    QCoreApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
