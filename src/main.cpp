#include "main_window.h"
#include "rental_repository.h"
#include "rental_service.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QStandardPaths>

/// @brief Запускает приложение, открывает базу и создаёт главное окно.
int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("sport-equipment-rental");

    QCommandLineParser parser;
    parser.setApplicationDescription("Система проката спортивного инвентаря");
    parser.addHelpOption();
    const QCommandLineOption databaseOption("database", "Путь к файлу SQLite.", "файл");
    parser.addOption(databaseOption);
    parser.process(app);

    try {
        QString databasePath = parser.value(databaseOption);
        if (!parser.isSet(databaseOption)) {
            const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
            if (dataDir.isEmpty()) {
                throw rental::RentalError("Не удалось определить папку для базы SQLite.");
            }
            databasePath = QDir(dataDir).filePath("rental.sqlite");
        }
        const QFileInfo databaseFile(databasePath);
        if (databasePath.isEmpty() || !QDir().mkpath(databaseFile.absolutePath())) {
            throw rental::RentalError("Не удалось создать папку для базы SQLite.");
        }

        rental::RentalRepository repository(databaseFile.absoluteFilePath());
        rental::RentalService service(repository);
        rental::MainWindow window(service);
        window.show();
        return app.exec();
    } catch (const std::exception &error) {
        QMessageBox box(QMessageBox::Critical, "Ошибка запуска", QString::fromUtf8(error.what()),
                        QMessageBox::Ok);
        box.setTextFormat(Qt::PlainText);
        box.exec();
        return 1;
    }
}
