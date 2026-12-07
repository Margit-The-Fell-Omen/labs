#include "database.h"
#include "mainwindow.h"
#include "querycatalog.h"
#include "rentalservice.h"
#include "xlsxwriter.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDateTime>
#include <QFileInfo>
#include <QFont>
#include <QIcon>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QSqlTableModel>
#include <QStringConverter>
#include <QTemporaryDir>
#include <QTextStream>
#include <QTimer>

namespace {

class TransactionGuard
{
public:
    explicit TransactionGuard(const QSqlDatabase &database)
        : m_database(database)
    {
        m_active = m_database.transaction();
    }

    ~TransactionGuard()
    {
        if (m_active)
            m_database.rollback();
    }

    bool isActive() const { return m_active; }

private:
    QSqlDatabase m_database;
    bool m_active = false;
};

int runSelfTest()
{
    QTextStream out(stdout);
    out.setEncoding(QStringConverter::Utf8);

    Database database;
    QString error;
    if (!database.open(defaultDatabaseConfig(), &error)) {
        out << "ОШИБКА подключения к PostgreSQL: " << error << '\n';
        return 1;
    }
    out << "PostgreSQL: " << database.description() << '\n';

    QSqlTableModel filmModel(nullptr, database.handle());
    filmModel.setTable(QStringLiteral("film"));
    filmModel.setEditStrategy(QSqlTableModel::OnManualSubmit);
    if (!filmModel.select() || filmModel.rowCount() != 20) {
        out << "ОШИБКА: не удалось прочитать таблицу film\n";
        return 1;
    }
    const int newRow = filmModel.rowCount();
    if (!filmModel.insertRow(newRow)) {
        out << "ОШИБКА: не удалось добавить строку\n";
        return 1;
    }
    const QSqlRecord filmRecord = filmModel.record();
    filmModel.setData(filmModel.index(newRow, filmRecord.indexOf(QStringLiteral("title"))),
                      QStringLiteral("Тестовый фильм"));
    filmModel.setData(filmModel.index(newRow, filmRecord.indexOf(QStringLiteral("release_year"))),
                      2026);
    filmModel.setData(filmModel.index(newRow, filmRecord.indexOf(QStringLiteral("duration"))),
                      90);
    filmModel.setData(filmModel.index(newRow, filmRecord.indexOf(QStringLiteral("rating"))),
                      7.5);
    filmModel.setData(filmModel.index(newRow, filmRecord.indexOf(QStringLiteral("publisher_id"))),
                      1);
    if (!filmModel.submitAll() || filmModel.rowCount() != 21) {
        out << "ОШИБКА: не удалось сохранить новую строку: "
            << filmModel.lastError().text() << '\n';
        return 1;
    }
    int insertedRow = -1;
    for (int row = 0; row < filmModel.rowCount(); ++row) {
        if (filmModel.data(filmModel.index(row, filmRecord.indexOf(QStringLiteral("title"))))
                .toString() == QStringLiteral("Тестовый фильм")) {
            insertedRow = row;
            break;
        }
    }
    if (insertedRow < 0) {
        out << "ОШИБКА: добавленная строка не найдена\n";
        return 1;
    }
    filmModel.setData(filmModel.index(insertedRow,
                                      filmRecord.indexOf(QStringLiteral("title"))),
                      QStringLiteral("Тестовый фильм (изменён)"));
    if (!filmModel.submitAll()
        || filmModel.data(filmModel.index(insertedRow,
                                          filmRecord.indexOf(QStringLiteral("title"))))
               .toString() != QStringLiteral("Тестовый фильм (изменён)")) {
        out << "ОШИБКА: не удалось изменить тестовую строку\n";
        return 1;
    }
    if (!filmModel.removeRow(insertedRow) || !filmModel.submitAll()
        || filmModel.rowCount() != 20) {
        out << "ОШИБКА: не удалось удалить тестовую строку\n";
        return 1;
    }
    out << "CRUD QSqlTableModel: добавление, изменение и удаление строки — OK\n";
    filmModel.clear();

    TransactionGuard transaction(database.handle());
    if (!transaction.isActive()) {
        out << "ОШИБКА: не удалось начать тестовую транзакцию\n";
        return 1;
    }

    const QStringList tables = database.tables();
    out << "Таблиц: " << tables.size() << '\n';
    if (tables.size() != 9) {
        out << "ОШИБКА: ожидалось 9 таблиц\n";
        return 1;
    }

    if (database.rowCount(QStringLiteral("film")) != 20
        || database.rowCount(QStringLiteral("disk")) != 20
        || database.rowCount(QStringLiteral("client")) != 10) {
        out << "ОШИБКА: демонстрационные данные заполнены неверно\n";
        return 1;
    }
    out << "Демонстрационные данные: film=20, disk=20, client=10 — OK\n";

    const QVector<QueryDefinition> queries = queryCatalog();
    int totalRows = 0;
    for (const QueryDefinition &query : queries) {
        QSqlQuery statement(database.handle());
        if (!statement.exec(query.sql)) {
            out << "ОШИБКА запроса " << query.id << ": "
                << statement.lastError().text() << '\n';
            return 1;
        }
        int rows = 0;
        while (statement.next())
            ++rows;
        totalRows += rows;
        out << "  " << query.id << " — " << rows << " строк — OK\n";
    }
    out << "Выполнено запросов: " << queries.size()
        << ", суммарно строк: " << totalRows << '\n';

    QTemporaryDir temporary;
    if (!temporary.isValid()) {
        out << "ОШИБКА: не удалось создать временный каталог\n";
        return 1;
    }
    const QueryDefinition *exportQuery = findQuery(QStringLiteral("L6-4"));
    QSqlQueryModel model;
    model.setQuery(exportQuery->sql, database.handle());
    while (model.canFetchMore())
        model.fetchMore();
    const QString exportPath = temporary.filePath(QStringLiteral("selftest.xlsx"));
    if (!XlsxWriter::writeModel(exportPath, &model, QStringLiteral("Проверка"),
                                QStringLiteral("video_rental"),
                                QStringLiteral("Самотестирование экспорта"), &error)) {
        out << "ОШИБКА экспорта: " << error << '\n';
        return 1;
    }
    if (QFileInfo(exportPath).size() <= 0) {
        out << "ОШИБКА: файл экспорта пуст\n";
        return 1;
    }
    out << "Экспорт XLSX: " << QFileInfo(exportPath).size() << " байт — OK\n";


    {
        QSqlQuery savepoint(database.handle());
        if (!savepoint.exec(QStringLiteral("SAVEPOINT fk_test"))) {
            out << "ОШИБКА: не удалось создать SAVEPOINT\n";
            return 1;
        }
        QSqlQuery invalidDelete(database.handle());
        const bool deleted = invalidDelete.exec(
            QStringLiteral("DELETE FROM tariff WHERE tariff_id = 3"));
        QSqlQuery rollback(database.handle());
        rollback.exec(QStringLiteral("ROLLBACK TO SAVEPOINT fk_test"));
        if (deleted) {
            out << "ОШИБКА: удаление используемого тарифа не было запрещено\n";
            return 1;
        }
        if (database.rowCount(QStringLiteral("tariff")) != 7) {
            out << "ОШИБКА: тариф был удалён несмотря на внешний ключ\n";
            return 1;
        }
        out << "Внешний ключ: удаление используемого тарифа запрещено — OK\n";
    }

    RentalService rentalService(&database);
    const RentalQuote issueQuote = rentalService.previewIssue(1, 1);
    if (!issueQuote.valid) {
        out << "ОШИБКА бизнес-логики: " << issueQuote.error << '\n';
        return 1;
    }
    if (rentalService.previewIssue(2, 1).valid) {
        out << "ОШИБКА: клиент без учётной записи допущен к прокату\n";
        return 1;
    }
    if (rentalService.previewIssue(1, 5).valid) {
        out << "ОШИБКА: занятый диск допущен к выдаче\n";
        return 1;
    }

    QString rentalError;
    QString rentalMessage;
    if (!rentalService.issue(1, 1, &rentalError, &rentalMessage)) {
        out << "ОШИБКА выдачи диска: " << rentalError << '\n';
        return 1;
    }
    int rentalId = -1;
    for (const ActiveRental &rental : rentalService.activeRentals()) {
        if (rental.diskId == 1 && rental.clientId == 1) {
            rentalId = rental.rentalId;
            break;
        }
    }
    if (rentalId < 0) {
        out << "ОШИБКА: выданная аренда не найдена\n";
        return 1;
    }
    const RentalQuote returnQuote = rentalService.previewReturn(rentalId);
    if (!returnQuote.valid
        || !rentalService.acceptReturn(rentalId, &rentalError, &rentalMessage)) {
        out << "ОШИБКА возврата диска: " << rentalError << '\n';
        return 1;
    }
    const RentalStats stats = rentalService.stats();
    if (stats.active != 2 || stats.overdue != 1 || stats.available != 18) {
        out << "ОШИБКА статистики проката: active=" << stats.active
            << ", overdue=" << stats.overdue
            << ", available=" << stats.available << '\n';
        return 1;
    }
    out << "Бизнес-логика: выдача, проверки, возврат и статистика — OK\n";

    if (!database.addColumn(QStringLiteral("film"), QStringLiteral("audit_note"),
                            QStringLiteral("TEXT"), false, QStringLiteral("проверка"),
                            &error)) {
        out << "ОШИБКА добавления поля: " << error << '\n';
        return 1;
    }
    if (!database.renameColumn(QStringLiteral("film"), QStringLiteral("audit_note"),
                               QStringLiteral("audit_comment"), &error)) {
        out << "ОШИБКА переименования поля: " << error << '\n';
        return 1;
    }
    if (!database.dropColumn(QStringLiteral("film"), QStringLiteral("audit_comment"),
                             &error)) {
        out << "ОШИБКА удаления поля: " << error << '\n';
        return 1;
    }
    for (const ColumnInfo &column : database.columns(QStringLiteral("film"))) {
        if (column.name == QStringLiteral("audit_comment")) {
            out << "ОШИБКА: поле не удалено\n";
            return 1;
        }
    }
    out << "ALTER TABLE: добавление, переименование и удаление поля — OK\n";
    out << "SELF-TEST OK (база не изменена)\n";
    return 0;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName(QStringLiteral("video_rental_admin"));
    QApplication::setApplicationDisplayName(QStringLiteral("video_rental — администратор БД"));
    QApplication::setOrganizationName(QStringLiteral("BSUIR"));
    QApplication::setOrganizationDomain(QStringLiteral("bsuir.by"));
    QApplication::setStyle(QStringLiteral("Fusion"));

    QFont font(QStringLiteral("Liberation Sans"), 10);
    application.setFont(font);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Приложение для работы с базой данных video_rental (ЛР7–8)."));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption hostOption(
        QStringLiteral("host"),
        QStringLiteral("Хост PostgreSQL (по умолчанию 127.0.0.1)."),
        QStringLiteral("host"));
    QCommandLineOption portOption(
        QStringLiteral("port"),
        QStringLiteral("Порт PostgreSQL (по умолчанию 55432)."),
        QStringLiteral("port"));
    QCommandLineOption dbOption(
        {QStringLiteral("d"), QStringLiteral("db"), QStringLiteral("dbname")},
        QStringLiteral("Имя базы данных PostgreSQL."),
        QStringLiteral("name"));
    QCommandLineOption userOption(
        QStringLiteral("user"),
        QStringLiteral("Пользователь PostgreSQL."),
        QStringLiteral("user"));
    QCommandLineOption passwordOption(
        QStringLiteral("password"),
        QStringLiteral("Пароль PostgreSQL."),
        QStringLiteral("password"));
    QCommandLineOption screenshotOption(
        QStringLiteral("screenshots"),
        QStringLiteral("Сохранить серию снимков экрана в указанный каталог и выйти."),
        QStringLiteral("dir"));
    QCommandLineOption selfTestOption(
        QStringLiteral("self-test"),
        QStringLiteral("Выполнить самопроверку базы, запросов, бизнес-логики и экспорта."));
    parser.addOption(hostOption);
    parser.addOption(portOption);
    parser.addOption(dbOption);
    parser.addOption(userOption);
    parser.addOption(passwordOption);
    parser.addOption(screenshotOption);
    parser.addOption(selfTestOption);
    parser.process(application);

    if (parser.isSet(hostOption))
        qputenv("VIDEO_RENTAL_PG_HOST", parser.value(hostOption).toUtf8());
    if (parser.isSet(portOption))
        qputenv("VIDEO_RENTAL_PG_PORT", parser.value(portOption).toUtf8());
    if (parser.isSet(dbOption))
        qputenv("VIDEO_RENTAL_PG_DB", parser.value(dbOption).toUtf8());
    if (parser.isSet(userOption))
        qputenv("VIDEO_RENTAL_PG_USER", parser.value(userOption).toUtf8());
    if (parser.isSet(passwordOption))
        qputenv("VIDEO_RENTAL_PG_PASSWORD", parser.value(passwordOption).toUtf8());

    if (parser.isSet(selfTestOption))
        return runSelfTest();

    MainWindow window;
    window.show();

    if (parser.isSet(screenshotOption)) {
        const QString directory = QFileInfo(parser.value(screenshotOption)).absoluteFilePath();
        QTimer::singleShot(700, &application, [&window, directory] {
            window.captureTour(directory);
            QApplication::quit();
        });
    }

    return application.exec();
}
