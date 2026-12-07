#pragma once

#include <QDate>
#include <QString>
#include <QVector>

class Database;

struct RentalClientOption {
    int clientId = -1;
    QString fullName;
    int tariffId = -1;
    QString tariffName;
    double pricePerDay = 0;
    int maxDisks = 0;
    int activeRentals = 0;
    bool hasAccount = false;
    QString accountStatus;
};

struct RentalDiskOption {
    int diskId = -1;
    QString filmTitle;
    QString mediaType;
    int rentalPeriod = 0;
    double replacementCost = 0;
};

struct ActiveRental {
    int rentalId = -1;
    int diskId = -1;
    int clientId = -1;
    QString clientName;
    QString filmTitle;
    QString mediaType;
    QDate rentalDate;
    QDate dueDate;
    double rentalCost = 0;
    bool overdue = false;
    int overdueDays = 0;
};

struct RentalQuote {
    bool valid = false;
    QString error;
    QString clientName;
    QString filmTitle;
    QDate dueDate;
    double rentalCost = 0;
    double lateFee = 0;
    double total = 0;
    int overdueDays = 0;
    QString tariffName;
    double pricePerDay = 0;
    double replacementCost = 0;
};

struct RentalStats {
    int active = 0;
    int overdue = 0;
    int available = 0;
    double revenue = 0;
};

class RentalService
{
public:
    explicit RentalService(Database *database);

    QVector<RentalClientOption> clients(QString *error = nullptr);
    QVector<RentalDiskOption> availableDisks(QString *error = nullptr);
    QVector<ActiveRental> activeRentals(QString *error = nullptr);

    RentalQuote previewIssue(int clientId, int diskId);
    RentalQuote previewReturn(int rentalId);

    bool issue(int clientId, int diskId, QString *error, QString *message);
    bool acceptReturn(int rentalId, QString *error, QString *message);

    RentalStats stats();

    static QString money(double value);
    static QString dateText(const QDate &date);

private:
    Database *m_database = nullptr;
};
