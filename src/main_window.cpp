#include "main_window.h"

#include "rental_service.h"
#include "ui_client_form.h"
#include "ui_equipment_form.h"
#include "ui_issue_form.h"
#include "ui_rental_window.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>

#include <initializer_list>
#include <utility>

namespace rental {

const QLocale russian(QLocale::Russian, QLocale::Russia);

/// @brief Форматирует сумму в копейках для отображения в рублях.
static QString rublesText(qint64 kopecks)
{
    return russian.toString(kopecks / 100.0, 'f', 2) + QStringLiteral(" ₽");
}

/// @brief Форматирует дату для вывода в интерфейсе.
static QString dateText(const QDate &date)
{
    return date.toString(QStringLiteral("dd.MM.yyyy"));
}

/// @brief Возвращает название тарифа для интерфейса.
static QString tariffText(TariffKind tariff)
{
    return tariff == TariffKind::Daily ? QStringLiteral("Посуточный") : QStringLiteral("Недельный");
}

/// @brief Преобразует статус аренды в текст для таблицы.
static QString statusText(RentalStatus status)
{
    switch (status) {
    case RentalStatus::Active:
        return QStringLiteral("В аренде");
    case RentalStatus::Overdue:
        return QStringLiteral("Просрочено");
    case RentalStatus::Returned:
        return QStringLiteral("Возвращено");
    }
    return {};
}

/// @brief Показывает текст исключения в диалоговом окне.
static void showError(QWidget *parent, const std::exception &error)
{
    QMessageBox box(QMessageBox::Warning, "Ошибка операции", QString::fromUtf8(error.what()),
                    QMessageBox::Ok, parent);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

/// @brief Подбирает ширину столбцов и растягивает указанные столбцы.
static void setTableWidths(QTableWidget &table, std::initializer_list<int> stretchColumns)
{
    auto *header = table.horizontalHeader();
    header->setSectionResizeMode(QHeaderView::ResizeToContents);
    for (const int column : stretchColumns) {
        header->setSectionResizeMode(column, QHeaderView::Stretch);
    }
}

/// @brief Добавляет строку в таблицу и заполняет её ячейки.
static void appendRow(QTableWidget &table, const QStringList &values)
{
    const int row = table.rowCount();
    table.insertRow(row);
    for (int column = 0; column < values.size(); ++column) {
        table.setItem(row, column, new QTableWidgetItem(values.at(column)));
    }
}

/// @brief Возвращает номер выделенной строки или -1, если ничего не выделено.
static int selectedRow(const QTableWidget &table)
{
    const auto selection = table.selectionModel()->selectedRows();
    return selection.isEmpty() ? -1 : selection.first().row();
}

/// @brief Подключает кнопки формы и закрывает диалог после успешного сохранения.
template <typename SaveAction>
static void connectFormButtons(QDialog &dialog, QDialogButtonBox &buttons,
                               const QString &acceptText, SaveAction save)
{
    buttons.button(QDialogButtonBox::Ok)->setText(acceptText);
    buttons.button(QDialogButtonBox::Cancel)->setText("Отмена");
    QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, save] {
        try {
            save();
            dialog.accept();
        } catch (const std::exception &error) {
            showError(&dialog, error);
        }
    });
}

/// @brief Создаёт виджеты окна и связывает кнопки с обработчиками.
MainWindow::MainWindow(RentalService &service, QWidget *parent)
    : QMainWindow(parent), service_(service)
{
    Ui::RentalWindow ui;
    ui.setupUi(this);
    equipmentTable_ = ui.equipmentTable;
    clientsTable_ = ui.clientsTable;
    rentalsTable_ = ui.rentalsTable;
    activeOnly_ = ui.activeOnly;

    setTableWidths(*equipmentTable_, {1, 2});
    setTableWidths(*clientsTable_, {1});
    setTableWidths(*rentalsTable_, {1, 2});

    auto *refreshButton = new QPushButton("Обновить", ui.tabs);
    refreshButton->setObjectName("refresh");
    refreshButton->setShortcut(QKeySequence::Refresh);
    ui.tabs->setCornerWidget(refreshButton);

    connect(ui.addEquipment, &QPushButton::clicked, this, [this] { editEquipment({}); });
    connect(ui.editEquipment, &QPushButton::clicked, this, [this] {
        editEquipment(equipment_.at(selectedRow(*equipmentTable_)));
    });
    connect(ui.addClient, &QPushButton::clicked, this, [this] { editClient({}); });
    connect(ui.editClient, &QPushButton::clicked, this, [this] {
        editClient(clients_.at(selectedRow(*clientsTable_)));
    });
    connect(ui.issueRental, &QPushButton::clicked, this, &MainWindow::issueRental);
    connect(ui.returnRental, &QPushButton::clicked, this, [this] {
        returnRental(rentals_.at(selectedRow(*rentalsTable_)));
    });
    connect(activeOnly_, &QCheckBox::toggled, this, &MainWindow::filterRentals);
    connect(refreshButton, &QPushButton::clicked, this, [this] { refresh("Списки обновлены."); });

    connect(equipmentTable_, &QTableWidget::itemSelectionChanged, this, [this, button = ui.editEquipment] {
        button->setEnabled(selectedRow(*equipmentTable_) >= 0);
    });
    connect(clientsTable_, &QTableWidget::itemSelectionChanged, this, [this, button = ui.editClient] {
        button->setEnabled(selectedRow(*clientsTable_) >= 0);
    });
    connect(rentalsTable_, &QTableWidget::itemSelectionChanged, this, [this, button = ui.returnRental] {
        const int row = selectedRow(*rentalsTable_);
        button->setEnabled(row >= 0 && rentals_.at(row).isActive());
    });

    reloadTables();
}

/// @brief Получает данные из сервиса и заново заполняет таблицы.
void MainWindow::reloadTables()
{
    auto equipment = service_.equipment();
    auto clients = service_.clients();
    auto rentals = service_.rentals();

    for (auto *table : {equipmentTable_, clientsTable_, rentalsTable_}) {
        table->setRowCount(0);
    }
    equipment_ = std::move(equipment);
    clients_ = std::move(clients);
    rentals_ = std::move(rentals);

    for (const auto &item : equipment_) {
        appendRow(*equipmentTable_, {QString::number(item.id), item.name, item.category,
                                     rublesText(item.dailyRate), item.available ? "Свободен" : "В аренде"});
    }
    for (const auto &client : clients_) {
        appendRow(*clientsTable_, {QString::number(client.id), client.name, client.phone});
    }

    const QDate today = QDate::currentDate();
    for (const auto &rental : rentals_) {
        appendRow(*rentalsTable_, {QString::number(rental.id), rental.equipmentName, rental.clientName,
                                   dateText(rental.startedOn), dateText(rental.dueOn),
                                   dateText(rental.returnedOn), tariffText(rental.tariff),
                                   rublesText(rental.total), statusText(rental.statusOn(today))});
    }
    filterRentals();
}

/// @brief Обновляет таблицы и показывает сообщение об операции.
void MainWindow::refresh(const QString &message)
{
    try {
        reloadTables();
        statusBar()->showMessage(message, 5000);
    } catch (const std::exception &error) {
        showError(this, error);
    }
}

/// @brief Скрывает закрытые аренды, когда включён фильтр активных.
void MainWindow::filterRentals()
{
    const bool activeOnly = activeOnly_->isChecked();
    rentalsTable_->clearSelection();
    for (int row = 0; row < rentals_.size(); ++row) {
        rentalsTable_->setRowHidden(row, activeOnly && !rentals_.at(row).isActive());
    }
}

/// @brief Открывает форму добавления или изменения карточки инвентаря.
void MainWindow::editEquipment(const Equipment &item)
{
    const bool create = item.id == 0;
    Ui::EquipmentForm form;
    QDialog dialog(this);
    form.setupUi(&dialog);
    dialog.setWindowTitle(create ? "Добавить инвентарь" : "Изменить инвентарь");

    form.equipmentName->setMaxLength(maxNameLength);
    form.equipmentName->setText(item.name);
    form.equipmentCategory->setMaxLength(maxCategoryLength);
    form.equipmentCategory->setText(item.category);
    form.dailyRate->setLocale(russian);
    form.dailyRate->setGroupSeparatorShown(true);
    form.dailyRate->setRange(0.01, maxDailyRate / 100.0);
    form.dailyRate->setValue(create ? 100.0 : item.dailyRate / 100.0);

    connectFormButtons(dialog, *form.formButtons, "Сохранить", [this, id = item.id, &form] {
        service_.saveEquipment({id, form.equipmentName->text(), form.equipmentCategory->text(),
                                qRound64(form.dailyRate->value() * 100)});
    });

    if (dialog.exec() == QDialog::Accepted) {
        refresh("Карточка инвентаря сохранена.");
    }
}

/// @brief Открывает форму добавления или изменения карточки клиента.
void MainWindow::editClient(const Client &client)
{
    Ui::ClientForm form;
    QDialog dialog(this);
    form.setupUi(&dialog);
    dialog.setWindowTitle(client.id == 0 ? "Добавить клиента" : "Изменить клиента");

    form.clientName->setMaxLength(maxNameLength);
    form.clientName->setText(client.name);
    form.phone->setMaxLength(maxPhoneLength);
    form.phone->setText(client.phone);

    connectFormButtons(dialog, *form.formButtons, "Сохранить", [this, id = client.id, &form] {
        service_.saveClient({id, form.clientName->text(), form.phone->text()});
    });

    if (dialog.exec() == QDialog::Accepted) {
        refresh("Карточка клиента сохранена.");
    }
}

/// @brief Открывает форму выдачи, показывает расчёт и оформляет аренду.
void MainWindow::issueRental()
{
    QList<Equipment> available;
    for (const auto &item : equipment_) {
        if (item.available) {
            available.append(item);
        }
    }
    if (available.isEmpty() || clients_.isEmpty()) {
        QMessageBox::information(this, "Выдача инвентаря",
                                 "Для выдачи нужны свободный инвентарь и карточка клиента.");
        return;
    }

    const QDate today = QDate::currentDate();
    Ui::IssueForm form;
    QDialog dialog(this);
    form.setupUi(&dialog);

    for (const auto &item : available) {
        form.equipment->addItem(QStringLiteral("№%1 — %2").arg(item.id).arg(item.name));
    }
    for (const auto &client : clients_) {
        form.client->addItem(QStringLiteral("№%1 — %2").arg(client.id).arg(client.name));
    }

    form.days->setRange(1, maxRentalDays);
    form.tariff->addItem(tariffText(TariffKind::Daily), static_cast<int>(TariffKind::Daily));
    form.tariff->addItem("Недельный (7 дней по цене 6)", static_cast<int>(TariffKind::Weekly));
    form.issuedOn->setText(dateText(today));

    // Получаем тип тарифа из данных выпадающего списка.
    const auto selectedTariff = [&form] {
        return static_cast<TariffKind>(form.tariff->currentData().toInt());
    };
    // Пересчитываем дату возврата и цену при изменении полей формы.
    const auto updateQuote = [&form, &available, today, selectedTariff] {
        const auto &item = available.at(form.equipment->currentIndex());
        const int days = form.days->value();
        form.dueOn->setText(dateText(today.addDays(days)));
        form.pricePreview->setText(rublesText(RentalService::quote(item.dailyRate, days, selectedTariff())));
    };
    connect(form.equipment, &QComboBox::currentIndexChanged, &dialog, updateQuote);
    connect(form.tariff, &QComboBox::currentIndexChanged, &dialog, updateQuote);
    connect(form.days, &QSpinBox::valueChanged, &dialog, updateQuote);
    updateQuote();

    connectFormButtons(dialog, *form.formButtons, "Выдать", [this, &form, &available, today, selectedTariff] {
        const auto &item = available.at(form.equipment->currentIndex());
        const auto &client = clients_.at(form.client->currentIndex());
        service_.issueRental(item, client.id, today, form.days->value(), selectedTariff());
    });

    if (dialog.exec() == QDialog::Accepted) {
        refresh("Аренда оформлена.");
    }
}

/// @brief Запрашивает подтверждение и регистрирует возврат через сервис.
void MainWindow::returnRental(const Rental &rental)
{
    const qint64 rentalId = rental.id;

    QMessageBox confirm(QMessageBox::Question, "Принять возврат",
                        QStringLiteral("Закрыть аренду №%1 от %2?")
                            .arg(rentalId).arg(dateText(rental.startedOn)),
                        QMessageBox::Yes | QMessageBox::No, this);
    confirm.button(QMessageBox::Yes)->setText("Принять возврат");
    confirm.button(QMessageBox::No)->setText("Отмена");
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) {
        return;
    }

    try {
        service_.returnRental(rentalId, QDate::currentDate());
        refresh("Возврат зарегистрирован.");
    } catch (const std::exception &error) {
        showError(this, error);
    }
}

} // namespace rental
