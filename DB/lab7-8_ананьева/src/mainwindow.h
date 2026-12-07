#pragma once

#include <QHash>
#include <QMainWindow>
#include <QVector>

#include "querycatalog.h"

class Database;
class RentalPage;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSortFilterProxyModel;
class QSqlQueryModel;
class QSqlTableModel;
class QStackedWidget;
class QTableView;
class QTableWidget;
class QTreeWidget;
class QTreeWidgetItem;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void captureTour(const QString &directory);
    QString databaseDescription() const;

private:
    struct TablePage {
        QString table;
        QWidget *page = nullptr;
        QSqlTableModel *model = nullptr;
        QSortFilterProxyModel *proxy = nullptr;
        QTableView *view = nullptr;
        QLineEdit *search = nullptr;
        QLabel *recordsLabel = nullptr;
        QLabel *stateLabel = nullptr;
        QPushButton *saveButton = nullptr;
        QPushButton *cancelButton = nullptr;
    };

    struct QueryPage {
        QString id;
        QWidget *page = nullptr;
        QSqlQueryModel *model = nullptr;
        QTableView *view = nullptr;
        QLabel *statusLabel = nullptr;
        QLabel *rowsLabel = nullptr;
        QPlainTextEdit *sqlView = nullptr;
        QPushButton *runButton = nullptr;
        QPushButton *exportButton = nullptr;
    };

    void buildUi();
    QWidget *buildSidebar();
    QWidget *buildWelcomePage();
    void buildTablePage(const QString &table);
    void buildQueryPage(const QueryDefinition &query);

    void refreshWelcome();
    void updateHeader(const QString &kind, const QString &id);
    void navigate(const QString &kind, const QString &id);
    void selectNav(const QString &kind, const QString &id);
    void onNavSelectionChanged();

    void openTablePage(TablePage &page);
    void updateTableState(TablePage &page);
    void addRecord(TablePage &page);
    void deleteRecords(TablePage &page);
    void saveTable(TablePage &page);
    void cancelTableChanges(TablePage &page);
    void filterTable(TablePage &page, const QString &text);
    void showAddColumnDialog(const QString &table);
    void showDeleteColumnDialog(const QString &table);
    void showRenameColumnDialog(const QString &table);
    void refreshTableAfterSchemaChange(const QString &table);

    void openQueryPage(QueryPage &page);
    void runQuery(QueryPage &page);
    void exportTable(const QString &table);
    void exportQuery(const QString &queryId);
    bool exportCurrentView(const QString &path, QString *error);
    QString defaultExportPath(const QString &prefix) const;

    void showAbout();
    void showStatusMessage(const QString &message, bool error = false);

    Database *m_db = nullptr;
    QTreeWidget *m_nav = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_welcomePage = nullptr;
    QLabel *m_overline = nullptr;
    QLabel *m_pageTitle = nullptr;
    QLabel *m_pageSubtitle = nullptr;
    QLabel *m_dbPill = nullptr;
    QLabel *m_statTables = nullptr;
    QLabel *m_statQueries = nullptr;
    QLabel *m_statFilms = nullptr;
    QLabel *m_statClients = nullptr;
    QLabel *m_statRentals = nullptr;
    QLabel *m_schemaSummary = nullptr;
    QTableWidget *m_schemaTable = nullptr;

    QHash<QString, TablePage> m_tablePages;
    QHash<QString, QueryPage> m_queryPages;
    QHash<QString, QTreeWidgetItem *> m_navItems;

    QString m_currentKind;
    QString m_currentId;
    QString m_lastExportDir;
    RentalPage *m_rentalPage = nullptr;
    bool m_syncingNav = false;
};
