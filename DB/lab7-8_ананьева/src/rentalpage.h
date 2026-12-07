#pragma once

#include <QWidget>

class Database;
class RentalService;
class QBoxLayout;
class QComboBox;
class QLabel;
class QPushButton;
class QResizeEvent;
class QTableWidget;

class RentalPage : public QWidget
{
    Q_OBJECT

public:
    explicit RentalPage(Database *database, QWidget *parent = nullptr);
    ~RentalPage() override;

    void refresh();

signals:
    void dataChanged();

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void refreshStats();
    void refreshClients();
    void refreshDisks();
    void refreshRentals();
    void refreshActiveTable();
    void updateIssuePreview();
    void updateReturnPreview();
    void issueRental();
    void acceptReturn();

    Database *m_database = nullptr;
    RentalService *m_service = nullptr;

    QLabel *m_activeValue = nullptr;
    QLabel *m_overdueValue = nullptr;
    QLabel *m_availableValue = nullptr;
    QLabel *m_revenueValue = nullptr;

    QComboBox *m_clients = nullptr;
    QComboBox *m_disks = nullptr;
    QComboBox *m_rentals = nullptr;
    QLabel *m_issuePreview = nullptr;
    QLabel *m_returnPreview = nullptr;
    QPushButton *m_issueButton = nullptr;
    QPushButton *m_returnButton = nullptr;
    QTableWidget *m_activeTable = nullptr;
    QLabel *m_activeCount = nullptr;
    QBoxLayout *m_mainRow = nullptr;
};
