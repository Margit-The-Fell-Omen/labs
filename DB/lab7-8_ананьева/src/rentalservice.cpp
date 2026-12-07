#include "rentalservice.h"

#include "database.h"

#include <QLocale>
#include <QSqlError>
#include <QSqlQuery>

namespace {

double roundedMoney(double value)
{
    return qRound(value * 100.0) / 100.0;
}

QString queryError(const QSqlQuery &query)
{
    return query.lastError().text();
}

} // namespace

RentalService::RentalService(Database *database)
    : m_database(database)
{
}

QVector<RentalClientOption> RentalService::clients(QString *error)
{
    QVector<RentalClientOption> result;
    if (!m_database)
        return result;

    QSqlQuery query(m_database->handle());
    const QString sql = QStringLiteral(
        "SELECT c.client_id, c.full_name, t.tariff_id, t.name, "
        "       t.price_per_day, t.max_simultaneous_disks, "
        "       a.account_id, a.status, "
        "       (SELECT COUNT(*) FROM disk_client dc "
        "        WHERE dc.client_id = c.client_id AND dc.return_date IS NULL) AS active_count "
        "FROM client c "
        "JOIN tariff t ON t.tariff_id = c.tariff_id "
        "LEFT JOIN account a ON a.account_id = c.account_id "
        "ORDER BY c.full_name");
    if (!query.exec(sql)) {
        if (error)
            *error = queryError(query);
        return result;
    }

    while (query.next()) {
        RentalClientOption option;
        option.clientId = query.value(0).toInt();
        option.fullName = query.value(1).toString();
        option.tariffId = query.value(2).toInt();
        option.tariffName = query.value(3).toString();
        option.pricePerDay = query.value(4).toDouble();
        option.maxDisks = query.value(5).toInt();
        option.hasAccount = !query.value(6).isNull();
        option.accountStatus = query.value(7).toString();
        option.activeRentals = query.value(8).toInt();
        result.append(option);
    }
    return result;
}

QVector<RentalDiskOption> RentalService::availableDisks(QString *error)
{
    QVector<RentalDiskOption> result;
    if (!m_database)
        return result;

    QSqlQuery query(m_database->handle());
    const QString sql = QStringLiteral(
        "SELECT d.disk_id, f.title, d.media_type, d.rental_period, d.replacement_cost "
        "FROM disk d "
        "JOIN film f ON f.film_id = d.film_id "
        "WHERE NOT EXISTS ("
        "    SELECT 1 FROM disk_client dc "
        "    WHERE dc.disk_id = d.disk_id AND dc.return_date IS NULL"
        ") "
        "ORDER BY f.title, d.media_type");
    if (!query.exec(sql)) {
        if (error)
            *error = queryError(query);
        return result;
    }

    while (query.next()) {
        RentalDiskOption option;
        option.diskId = query.value(0).toInt();
        option.filmTitle = query.value(1).toString();
        option.mediaType = query.value(2).toString();
        option.rentalPeriod = query.value(3).toInt();
        option.replacementCost = query.value(4).toDouble();
        result.append(option);
    }
    return result;
}

QVector<ActiveRental> RentalService::activeRentals(QString *error)
{
    QVector<ActiveRental> result;
    if (!m_database)
        return result;

    QSqlQuery query(m_database->handle());
    const QString sql = QStringLiteral(
        "SELECT dc.rental_id, dc.disk_id, dc.client_id, c.full_name, f.title, "
        "       d.media_type, dc.rental_date, dc.due_date, dc.rental_cost "
        "FROM disk_client dc "
        "JOIN client c ON c.client_id = dc.client_id "
        "JOIN disk d ON d.disk_id = dc.disk_id "
        "JOIN film f ON f.film_id = d.film_id "
        "WHERE dc.return_date IS NULL "
        "ORDER BY dc.due_date, c.full_name");
    if (!query.exec(sql)) {
        if (error)
            *error = queryError(query);
        return result;
    }

    const QDate today = QDate::currentDate();
    while (query.next()) {
        ActiveRental rental;
        rental.rentalId = query.value(0).toInt();
        rental.diskId = query.value(1).toInt();
        rental.clientId = query.value(2).toInt();
        rental.clientName = query.value(3).toString();
        rental.filmTitle = query.value(4).toString();
        rental.mediaType = query.value(5).toString();
        rental.rentalDate = query.value(6).toDate();
        rental.dueDate = query.value(7).toDate();
        rental.rentalCost = query.value(8).toDouble();
        rental.overdueDays = qMax(0, rental.dueDate.daysTo(today));
        rental.overdue = rental.overdueDays > 0;
        result.append(rental);
    }
    return result;
}

RentalQuote RentalService::previewIssue(int clientId, int diskId)
{
    RentalQuote quote;
    if (!m_database) {
        quote.error = QStringLiteral("База данных не подключена.");
        return quote;
    }

    QSqlQuery clientQuery(m_database->handle());
    clientQuery.prepare(QStringLiteral(
        "SELECT c.full_name, t.name, t.price_per_day, t.max_simultaneous_disks, "
        "       a.account_id, a.status, "
        "       (SELECT COUNT(*) FROM disk_client dc "
        "        WHERE dc.client_id = c.client_id AND dc.return_date IS NULL) "
        "FROM client c "
        "JOIN tariff t ON t.tariff_id = c.tariff_id "
        "LEFT JOIN account a ON a.account_id = c.account_id "
        "WHERE c.client_id = :client"));
    clientQuery.bindValue(QStringLiteral(":client"), clientId);
    if (!clientQuery.exec()) {
        quote.error = queryError(clientQuery);
        return quote;
    }
    if (!clientQuery.next()) {
        quote.error = QStringLiteral("Клиент не найден.");
        return quote;
    }

    quote.clientName = clientQuery.value(0).toString();
    quote.tariffName = clientQuery.value(1).toString();
    quote.pricePerDay = clientQuery.value(2).toDouble();
    const int maxDisks = clientQuery.value(3).toInt();
    const bool hasAccount = !clientQuery.value(4).isNull();
    const QString accountStatus = clientQuery.value(5).toString();
    const int activeCount = clientQuery.value(6).toInt();

    if (!hasAccount) {
        quote.error = QStringLiteral(
            "У клиента %1 отсутствует учётная запись, поэтому прокат невозможен.")
                          .arg(quote.clientName);
        return quote;
    }
    if (accountStatus != QStringLiteral("активен")) {
        quote.error = QStringLiteral("Учётная запись клиента %1 заблокирована.")
                          .arg(quote.clientName);
        return quote;
    }
    if (activeCount >= maxDisks) {
        quote.error = QStringLiteral(
            "Достигнут лимит тарифа «%1»: %2 из %3 дисков уже на руках.")
                          .arg(quote.tariffName)
                          .arg(activeCount)
                          .arg(maxDisks);
        return quote;
    }

    QSqlQuery diskQuery(m_database->handle());
    diskQuery.prepare(QStringLiteral(
        "SELECT f.title, d.media_type, d.rental_period, d.replacement_cost, "
        "       EXISTS(SELECT 1 FROM disk_client dc "
        "              WHERE dc.disk_id = d.disk_id AND dc.return_date IS NULL) "
        "FROM disk d "
        "JOIN film f ON f.film_id = d.film_id "
        "WHERE d.disk_id = :disk"));
    diskQuery.bindValue(QStringLiteral(":disk"), diskId);
    if (!diskQuery.exec()) {
        quote.error = queryError(diskQuery);
        return quote;
    }
    if (!diskQuery.next()) {
        quote.error = QStringLiteral("Диск не найден.");
        return quote;
    }

    quote.filmTitle = diskQuery.value(0).toString();
    const QString mediaType = diskQuery.value(1).toString();
    const int rentalPeriod = diskQuery.value(2).toInt();
    const double replacementCost = diskQuery.value(3).toDouble();
    const bool alreadyRented = diskQuery.value(4).toBool();

    if (alreadyRented) {
        quote.error = QStringLiteral(
            "Диск «%1» (%2) уже выдан другому клиенту.")
                          .arg(quote.filmTitle, mediaType);
        return quote;
    }

    quote.rentalCost = roundedMoney(quote.pricePerDay * rentalPeriod);
    quote.replacementCost = replacementCost;
    quote.dueDate = QDate::currentDate().addDays(rentalPeriod);
    quote.total = quote.rentalCost;
    quote.valid = true;
    quote.error.clear();
    return quote;
}

RentalQuote RentalService::previewReturn(int rentalId)
{
    RentalQuote quote;
    if (!m_database) {
        quote.error = QStringLiteral("База данных не подключена.");
        return quote;
    }

    QSqlQuery query(m_database->handle());
    query.prepare(QStringLiteral(
        "SELECT c.full_name, f.title, dc.rental_date, dc.due_date, "
        "       dc.rental_cost, t.price_per_day "
        "FROM disk_client dc "
        "JOIN client c ON c.client_id = dc.client_id "
        "JOIN tariff t ON t.tariff_id = c.tariff_id "
        "JOIN disk d ON d.disk_id = dc.disk_id "
        "JOIN film f ON f.film_id = d.film_id "
        "WHERE dc.rental_id = :rental AND dc.return_date IS NULL"));
    query.bindValue(QStringLiteral(":rental"), rentalId);
    if (!query.exec()) {
        quote.error = queryError(query);
        return quote;
    }
    if (!query.next()) {
        quote.error = QStringLiteral("Аренда не найдена или диск уже возвращён.");
        return quote;
    }

    quote.clientName = query.value(0).toString();
    quote.filmTitle = query.value(1).toString();
    const QDate dueDate = query.value(3).toDate();
    quote.rentalCost = query.value(4).toDouble();
    quote.pricePerDay = query.value(5).toDouble();
    quote.overdueDays = qMax(0, dueDate.daysTo(QDate::currentDate()));
    quote.dueDate = dueDate;
    quote.lateFee = roundedMoney(quote.overdueDays * quote.pricePerDay * 0.5);
    quote.total = roundedMoney(quote.rentalCost + quote.lateFee);
    quote.valid = true;
    return quote;
}

bool RentalService::issue(int clientId, int diskId, QString *error, QString *message)
{
    RentalQuote quote = previewIssue(clientId, diskId);
    if (!quote.valid) {
        if (error)
            *error = quote.error;
        return false;
    }

    QSqlQuery query(m_database->handle());
    query.prepare(QStringLiteral(
        "INSERT INTO disk_client "
        "(disk_id, client_id, rental_date, due_date, return_date, status, "
        " rental_cost, late_fee) "
        "VALUES (:disk, :client, CURRENT_DATE, :due, NULL, 'выдан', :cost, 0)"));
    query.bindValue(QStringLiteral(":disk"), diskId);
    query.bindValue(QStringLiteral(":client"), clientId);
    query.bindValue(QStringLiteral(":due"), quote.dueDate);
    query.bindValue(QStringLiteral(":cost"), quote.rentalCost);
    if (!query.exec()) {
        if (error)
            *error = queryError(query);
        return false;
    }

    if (message) {
        *message = QStringLiteral(
            "Диск «%1» выдан клиенту %2.\nСрок возврата: %3.\n"
            "Стоимость аренды: %4.")
                       .arg(quote.filmTitle, quote.clientName, dateText(quote.dueDate),
                            money(quote.rentalCost));
    }
    return true;
}

bool RentalService::acceptReturn(int rentalId, QString *error, QString *message)
{
    RentalQuote quote = previewReturn(rentalId);
    if (!quote.valid) {
        if (error)
            *error = quote.error;
        return false;
    }

    QSqlQuery query(m_database->handle());
    query.prepare(QStringLiteral(
        "UPDATE disk_client "
        "SET return_date = CURRENT_DATE, status = 'возвращён', late_fee = :late "
        "WHERE rental_id = :rental AND return_date IS NULL"));
    query.bindValue(QStringLiteral(":late"), quote.lateFee);
    query.bindValue(QStringLiteral(":rental"), rentalId);
    if (!query.exec()) {
        if (error)
            *error = queryError(query);
        return false;
    }
    if (query.numRowsAffected() <= 0) {
        if (error)
            *error = QStringLiteral("Аренда уже была закрыта.");
        return false;
    }

    if (message) {
        QString text = QStringLiteral(
            "Диск «%1» принят от клиента %2.\nСтоимость аренды: %3.")
                           .arg(quote.filmTitle, quote.clientName, money(quote.rentalCost));
        if (quote.overdueDays > 0) {
            text += QStringLiteral(
                "\nПросрочка: %1 дн. Пеня: %2.\nИтого к оплате: %3.")
                        .arg(quote.overdueDays)
                        .arg(money(quote.lateFee), money(quote.total));
        } else {
            text += QStringLiteral("\nПросрочки нет. Итого к оплате: %1.")
                        .arg(money(quote.total));
        }
        *message = text;
    }
    return true;
}

RentalStats RentalService::stats()
{
    RentalStats result;
    if (!m_database)
        return result;

    auto scalar = [this](const QString &sql, bool *ok) -> double {
        QSqlQuery query(m_database->handle());
        if (!query.exec(sql) || !query.next()) {
            if (ok)
                *ok = false;
            return 0;
        }
        if (ok)
            *ok = true;
        return query.value(0).toDouble();
    };

    bool ok = false;
    result.active = static_cast<int>(scalar(
        QStringLiteral("SELECT COUNT(*) FROM disk_client WHERE return_date IS NULL"), &ok));
    result.overdue = static_cast<int>(scalar(
        QStringLiteral("SELECT COUNT(*) FROM disk_client "
                       "WHERE return_date IS NULL AND due_date < CURRENT_DATE"), &ok));
    result.available = static_cast<int>(scalar(
        QStringLiteral("SELECT COUNT(*) FROM disk d WHERE NOT EXISTS ("
                       " SELECT 1 FROM disk_client dc "
                       " WHERE dc.disk_id = d.disk_id AND dc.return_date IS NULL)"), &ok));
    result.revenue = scalar(
        QStringLiteral("SELECT COALESCE(SUM(rental_cost + late_fee), 0) "
                       "FROM disk_client WHERE return_date IS NOT NULL"), &ok);
    return result;
}

QString RentalService::money(double value)
{
    QLocale locale(QLocale::Russian, QLocale::Belarus);
    return locale.toString(value, 'f', 2) + QStringLiteral(" BYN");
}

QString RentalService::dateText(const QDate &date)
{
    return date.toString(QStringLiteral("dd.MM.yyyy"));
}
