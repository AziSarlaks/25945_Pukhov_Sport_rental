#include "main_window.h"
#include "rental_repository.h"
#include "rental_service.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <gtest/gtest.h>

using rental::MainWindow;
using rental::RentalRepository;
using rental::RentalService;
using rental::TariffKind;

// Выполняет переданное действие в следующем модальном диалоге.
template <typename UseDialog>
static void inNextDialog(MainWindow &window, UseDialog useDialog)
{
    QTimer::singleShot(0, &window, [useDialog] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        ASSERT_NE(dialog, nullptr);
        useDialog(*dialog);
        if (dialog->isVisible()) {
            dialog->reject();
        }
    });
}

// Находит кнопку по имени виджета и программно нажимает её.
static void clickButton(QWidget &parent, const QString &name)
{
    auto *button = parent.findChild<QPushButton *>(name);
    ASSERT_NE(button, nullptr);
    ASSERT_TRUE(button->isEnabled());
    button->click();
}

// Нажимает кнопку подтверждения в форме.
static void submit(QDialog &dialog)
{
    auto *buttons = dialog.findChild<QDialogButtonBox *>("formButtons");
    ASSERT_NE(buttons, nullptr);
    buttons->button(QDialogButtonBox::Ok)->click();
}

class GuiTests : public testing::Test {
protected:
    RentalRepository repository{":memory:"};
    RentalService service{repository};
};

// Проверяем весь путь от создания карточек до выдачи и возврата через формы.
TEST_F(GuiTests, IssuesAndReturnsWithForms)
{
    MainWindow window(service);
    window.show();
    QCoreApplication::processEvents();

    auto *tabs = window.findChild<QTabWidget *>("tabs");
    auto *equipment = window.findChild<QTableWidget *>("equipmentTable");
    auto *clients = window.findChild<QTableWidget *>("clientsTable");
    auto *rentals = window.findChild<QTableWidget *>("rentalsTable");
    auto *editItem = window.findChild<QPushButton *>("editEquipment");
    auto *editPerson = window.findChild<QPushButton *>("editClient");
    auto *returnButton = window.findChild<QPushButton *>("returnRental");
    ASSERT_TRUE(tabs && equipment && clients && rentals);
    ASSERT_TRUE(editItem && editPerson && returnButton);
    ASSERT_TRUE(!editItem->isEnabled());
    ASSERT_TRUE(!editPerson->isEnabled());
    ASSERT_TRUE(!returnButton->isEnabled());
    ASSERT_EQ(tabs->count(), 3);
    ASSERT_EQ(equipment->rowCount(), 0);

    inNextDialog(window, [](QDialog &dialog) {
        auto *name = dialog.findChild<QLineEdit *>("equipmentName");
        auto *category = dialog.findChild<QLineEdit *>("equipmentCategory");
        auto *rate = dialog.findChild<QDoubleSpinBox *>("dailyRate");
        ASSERT_TRUE(name && category && rate);
        name->setText("Самокат");
        category->setText("Городской транспорт");
        rate->setValue(125.50);
        submit(dialog);
    });
    clickButton(window, "addEquipment");
    ASSERT_EQ(equipment->rowCount(), 1);
    ASSERT_EQ(equipment->item(0, 3)->text(), QStringLiteral("125,50 ₽"));
    ASSERT_EQ(equipment->item(0, 4)->text(), QStringLiteral("Свободен"));

    equipment->selectRow(0);
    inNextDialog(window, [](QDialog &dialog) {
        auto *name = dialog.findChild<QLineEdit *>("equipmentName");
        ASSERT_TRUE(name);
        ASSERT_EQ(name->text(), QStringLiteral("Самокат"));
        name->setText("Городской самокат");
        submit(dialog);
    });
    clickButton(window, "editEquipment");
    ASSERT_EQ(equipment->item(0, 1)->text(), QStringLiteral("Городской самокат"));

    tabs->setCurrentIndex(1);
    inNextDialog(window, [](QDialog &dialog) {
        auto *name = dialog.findChild<QLineEdit *>("clientName");
        auto *phone = dialog.findChild<QLineEdit *>("phone");
        ASSERT_TRUE(name && phone);
        name->setText("Анна Петрова");
        phone->setText("+7 (900) 000-00-00");
        submit(dialog);
    });
    clickButton(window, "addClient");
    ASSERT_EQ(clients->rowCount(), 1);
    ASSERT_EQ(clients->item(0, 1)->text(), QStringLiteral("Анна Петрова"));

    clients->selectRow(0);
    inNextDialog(window, [](QDialog &dialog) {
        auto *phone = dialog.findChild<QLineEdit *>("phone");
        ASSERT_TRUE(phone);
        ASSERT_EQ(phone->text(), QStringLiteral("+7 (900) 000-00-00"));
        phone->setText("555-12-34");
        submit(dialog);
    });
    clickButton(window, "editClient");
    ASSERT_EQ(clients->item(0, 2)->text(), QStringLiteral("555-12-34"));

    tabs->setCurrentIndex(2);
    inNextDialog(window, [](QDialog &dialog) {
        auto *itemBox = dialog.findChild<QComboBox *>("equipment");
        auto *clientBox = dialog.findChild<QComboBox *>("client");
        auto *days = dialog.findChild<QSpinBox *>("days");
        auto *tariff = dialog.findChild<QComboBox *>("tariff");
        auto *total = dialog.findChild<QLabel *>("pricePreview");
        ASSERT_TRUE(itemBox && clientBox && days && tariff && total);
        ASSERT_EQ(itemBox->count(), 1);
        ASSERT_EQ(clientBox->count(), 1);
        ASSERT_EQ(total->text(), QStringLiteral("125,50 ₽"));
        days->setValue(8);
        tariff->setCurrentIndex(1);
        ASSERT_EQ(total->text(), QStringLiteral("878,50 ₽"));
        submit(dialog);
    });
    clickButton(window, "issueRental");

    ASSERT_EQ(rentals->rowCount(), 1);
    ASSERT_EQ(rentals->item(0, 1)->text(), QStringLiteral("Городской самокат"));
    ASSERT_EQ(rentals->item(0, 2)->text(), QStringLiteral("Анна Петрова"));
    ASSERT_EQ(rentals->item(0, 6)->text(), QStringLiteral("Недельный"));
    ASSERT_EQ(rentals->item(0, 7)->text(), QStringLiteral("878,50 ₽"));
    ASSERT_EQ(rentals->item(0, 8)->text(), QStringLiteral("В аренде"));
    ASSERT_EQ(equipment->item(0, 4)->text(), QStringLiteral("В аренде"));
    ASSERT_TRUE(!returnButton->isEnabled());

    rentals->selectRow(0);
    inNextDialog(window, [](QDialog &dialog) {
        auto *box = qobject_cast<QMessageBox *>(&dialog);
        ASSERT_TRUE(box && box->button(QMessageBox::No));
        box->button(QMessageBox::No)->click();
    });
    clickButton(window, "returnRental");
    ASSERT_EQ(rentals->item(0, 8)->text(), QStringLiteral("В аренде"));

    inNextDialog(window, [](QDialog &dialog) {
        auto *box = qobject_cast<QMessageBox *>(&dialog);
        ASSERT_TRUE(box && box->button(QMessageBox::Yes));
        box->button(QMessageBox::Yes)->click();
    });
    clickButton(window, "returnRental");
    ASSERT_EQ(rentals->item(0, 8)->text(), QStringLiteral("Возвращено"));
    ASSERT_EQ(equipment->item(0, 4)->text(), QStringLiteral("Свободен"));

    rentals->selectRow(0);
    auto *activeOnly = window.findChild<QCheckBox *>("activeOnly");
    ASSERT_TRUE(activeOnly);
    ASSERT_TRUE(!returnButton->isEnabled());
    activeOnly->setChecked(true);
    ASSERT_TRUE(rentals->isRowHidden(0));
    activeOnly->setChecked(false);
    ASSERT_TRUE(!rentals->isRowHidden(0));
}

// Проверяем отображение просрочки и недоступность занятого инвентаря.
TEST_F(GuiTests, ShowsOverdueAndGuardsUnavailable)
{
    const auto itemId = service.saveEquipment({0, "Ракетка", "Теннис", 25'000});
    const auto clientId = service.saveClient({0, "Олег", "12345"});
    service.issueRental(service.equipment().first(), clientId, QDate::currentDate().addDays(-3),
                         1, TariffKind::Daily);

    MainWindow window(service);
    window.show();
    QCoreApplication::processEvents();
    auto *tabs = window.findChild<QTabWidget *>("tabs");
    auto *rentals = window.findChild<QTableWidget *>("rentalsTable");
    auto *activeOnly = window.findChild<QCheckBox *>("activeOnly");
    ASSERT_TRUE(tabs && rentals && activeOnly);
    tabs->setCurrentIndex(2);
    ASSERT_EQ(rentals->rowCount(), 1);
    ASSERT_EQ(rentals->item(0, 8)->text(), QStringLiteral("Просрочено"));
    activeOnly->setChecked(true);
    ASSERT_TRUE(!rentals->isRowHidden(0));

    inNextDialog(window, [](QDialog &dialog) {
        auto *box = qobject_cast<QMessageBox *>(&dialog);
        ASSERT_TRUE(box && box->button(QMessageBox::Ok));
        ASSERT_EQ(box->windowTitle(), QStringLiteral("Выдача инвентаря"));
        box->button(QMessageBox::Ok)->click();
    });
    clickButton(window, "issueRental");
    ASSERT_EQ(rentals->rowCount(), 1);

    service.saveEquipment({itemId, "Теннисная ракетка", "Теннис", 25'000});
    clickButton(window, "refresh");
    ASSERT_EQ(rentals->item(0, 1)->text(), QStringLiteral("Теннисная ракетка"));
}

// Проверяем, что после ошибки ввода пользователь может исправить форму.
TEST_F(GuiTests, KeepsFormOpenOnValidationError)
{
    MainWindow window(service);
    window.show();
    QCoreApplication::processEvents();

    inNextDialog(window, [&window](QDialog &dialog) {
        inNextDialog(window, [](QDialog &warning) {
            auto *box = qobject_cast<QMessageBox *>(&warning);
            ASSERT_TRUE(box && box->button(QMessageBox::Ok));
            ASSERT_EQ(box->windowTitle(), QStringLiteral("Ошибка операции"));
            ASSERT_TRUE(box->text().contains("Введите название"));
            box->button(QMessageBox::Ok)->click();
        });
        submit(dialog);
        ASSERT_TRUE(dialog.isVisible());

        auto *name = dialog.findChild<QLineEdit *>("equipmentName");
        auto *category = dialog.findChild<QLineEdit *>("equipmentCategory");
        ASSERT_TRUE(name && category);
        name->setText("Гандбольный мяч");
        category->setText("Гандбол");
        submit(dialog);
    });
    clickButton(window, "addEquipment");
    ASSERT_EQ(service.equipment().size(), 1);
    ASSERT_EQ(service.equipment().first().name, QStringLiteral("Гандбольный мяч"));
}

// Запускает тесты интерфейса с QApplication.
int main(int argc, char **argv)
{
    testing::InitGoogleTest(&argc, argv);
    QApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
