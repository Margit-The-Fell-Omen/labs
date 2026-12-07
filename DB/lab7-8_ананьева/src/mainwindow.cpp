#include "mainwindow.h"

#include "database.h"
#include "rentalpage.h"
#include "xlsxwriter.h"

#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCalendarWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QComboBox>
#include <QCursor>
#include <QDateEdit>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QSqlTableModel>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTableWidget>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QToolTip>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QXmlStreamWriter>

#include <algorithm>
#include <cmath>
#include <functional>

namespace {

constexpr int KindRole = Qt::UserRole + 1;
constexpr int IdRole = Qt::UserRole + 2;
constexpr int TableNameRole = Qt::UserRole + 3;

QLabel *makeLabel(const QString &text, const QString &objectName = QString(),
                  QWidget *parent = nullptr)
{
    auto *label = new QLabel(text, parent);
    if (!objectName.isEmpty())
        label->setObjectName(objectName);
    return label;
}

QPushButton *makeButton(const QString &text, const QString &objectName,
                        QWidget *parent = nullptr)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName(objectName);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

QFrame *makeCard(QWidget *parent = nullptr, bool withShadow = true)
{
    auto *card = new QFrame(parent);
    card->setObjectName(QStringLiteral("Card"));
    card->setFrameShape(QFrame::NoFrame);
    if (withShadow) {
        auto *shadow = new QGraphicsDropShadowEffect(card);
        shadow->setBlurRadius(28);
        shadow->setOffset(0, 7);
        shadow->setColor(QColor(15, 23, 42, 24));
        card->setGraphicsEffect(shadow);
    }
    return card;
}

QPixmap makeLogoPixmap(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient gradient(0, 0, size, size);
    gradient.setColorAt(0.0, QColor(QStringLiteral("#14B8A6")));
    gradient.setColorAt(1.0, QColor(QStringLiteral("#0F766E")));
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(QRectF(0, 0, size, size), size * 0.24, size * 0.24);

    const qreal x = size * 0.26;
    const qreal y = size * 0.21;
    const qreal w = size * 0.48;
    const qreal h = size * 0.58;
    QPen pen(QColor(255, 255, 255, 242), size * 0.055, Qt::SolidLine,
             Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QRectF(x, y, w, h * 0.17));
    painter.drawLine(QPointF(x, y + h * 0.085), QPointF(x, y + h * 0.76));
    painter.drawLine(QPointF(x + w, y + h * 0.085), QPointF(x + w, y + h * 0.76));
    painter.drawArc(QRectF(x, y + h * 0.67, w, h * 0.17), 180 * 16, 180 * 16);
    painter.drawArc(QRectF(x, y + h * 0.34, w, h * 0.17), 180 * 16, 180 * 16);

    return pixmap;
}

QPixmap makeHeroArtPixmap(int size)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 22));
    painter.drawEllipse(QRectF(size * 0.04, size * 0.04, size * 0.92, size * 0.92));
    painter.setBrush(QColor(255, 255, 255, 18));
    painter.drawEllipse(QRectF(size * 0.16, size * 0.16, size * 0.68, size * 0.68));

    const qreal x = size * 0.29;
    const qreal y = size * 0.22;
    const qreal w = size * 0.42;
    const qreal h = size * 0.56;
    QPen pen(QColor(255, 255, 255, 235), size * 0.035, Qt::SolidLine,
             Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QRectF(x, y, w, h * 0.16));
    painter.drawLine(QPointF(x, y + h * 0.08), QPointF(x, y + h * 0.76));
    painter.drawLine(QPointF(x + w, y + h * 0.08), QPointF(x + w, y + h * 0.76));
    painter.drawArc(QRectF(x, y + h * 0.68, w, h * 0.16), 180 * 16, 180 * 16);
    painter.drawArc(QRectF(x, y + h * 0.36, w, h * 0.16), 180 * 16, 180 * 16);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 215));
    painter.drawEllipse(QPointF(size * 0.81, size * 0.23), size * 0.042, size * 0.042);
    painter.setBrush(QColor(255, 255, 255, 140));
    painter.drawEllipse(QPointF(size * 0.17, size * 0.72), size * 0.025, size * 0.025);
    painter.drawEllipse(QPointF(size * 0.84, size * 0.72), size * 0.018, size * 0.018);

    return pixmap;
}

QIcon dotIcon(const QColor &color)
{
    QPixmap pixmap(14, 14);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawEllipse(QRectF(4, 4, 6, 6));
    return QIcon(pixmap);
}

QIcon sidebarTableIcon()
{
    return dotIcon(QColor(QStringLiteral("#2DD4BF")));
}

QIcon sidebarQueryIcon(const QString &lab)
{
    if (lab == QStringLiteral("ЛР5"))
        return dotIcon(QColor(QStringLiteral("#FBBF24")));
    if (lab == QStringLiteral("ЛР6"))
        return dotIcon(QColor(QStringLiteral("#A78BFA")));
    return dotIcon(QColor(QStringLiteral("#38BDF8")));
}

void repolish(QWidget *widget)
{
    if (!widget)
        return;
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
    widget->update();
}

QString tableSheetName(const QString &table)
{
    return tableTitle(table);
}

void applyTableHeaders(QSqlTableModel *model, const QString &table)
{
    if (!model)
        return;
    const QSqlRecord record = model->record();
    for (int column = 0; column < model->columnCount(); ++column) {
        const QString field = record.fieldName(column);
        model->setHeaderData(column, Qt::Horizontal, columnTitle(table, field));
    }
}

void resizeDataColumns(QTableView *view, int maxWidth = 330)
{
    if (!view || !view->model())
        return;
    QHeaderView *header = view->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Interactive);
    view->resizeColumnsToContents();
    for (int column = 0; column < view->model()->columnCount(); ++column) {
        const int width = header->sectionSize(column);
        if (width < 92)
            header->resizeSection(column, 92);
        else if (width > maxWidth)
            header->resizeSection(column, maxWidth);
    }
    header->setStretchLastSection(true);
}

QTableView *makeDataTable(QWidget *parent, const QString &objectName = QStringLiteral("DataTable"));

class DataItemDelegate : public QStyledItemDelegate
{
public:
    explicit DataItemDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(36);
        return size;
    }

    void initStyleOption(QStyleOptionViewItem *option,
                         const QModelIndex &index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        const QVariant value = index.data(Qt::DisplayRole);
        const int typeId = value.typeId();
        if (typeId == QMetaType::Int || typeId == QMetaType::LongLong
            || typeId == QMetaType::UInt || typeId == QMetaType::ULongLong
            || typeId == QMetaType::Double || typeId == QMetaType::Float) {
            option->displayAlignment = Qt::AlignRight | Qt::AlignVCenter;
        }
    }

    QString displayText(const QVariant &value, const QLocale &locale) const override
    {
        const int typeId = value.typeId();
        if (typeId == QMetaType::Double || typeId == QMetaType::Float) {
            const double number = value.toDouble();
            if (number == std::floor(number))
                return QString::number(static_cast<qlonglong>(number));
            return QString::number(number, 'f', 2);
        }
        return QStyledItemDelegate::displayText(value, locale);
    }
};

QTableView *makeDataTable(QWidget *parent, const QString &objectName)
{
    auto *view = new QTableView(parent);
    view->setObjectName(objectName);
    view->setAlternatingRowColors(true);
    view->setShowGrid(false);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::ExtendedSelection);
    view->setEditTriggers(QAbstractItemView::DoubleClicked
                          | QAbstractItemView::EditKeyPressed
                          | QAbstractItemView::SelectedClicked);
    view->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    view->setTextElideMode(Qt::ElideRight);
    view->setWordWrap(false);
    view->verticalHeader()->setVisible(false);
    view->horizontalHeader()->setHighlightSections(false);
    view->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    view->setItemDelegate(new DataItemDelegate(view));
    return view;
}

class DateDelegate : public QStyledItemDelegate
{
public:
    explicit DateDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &) const override
    {
        auto *editor = new QDateEdit(parent);
        editor->setCalendarPopup(true);
        editor->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        return editor;
    }

    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        auto *dateEdit = qobject_cast<QDateEdit *>(editor);
        QDate date = QDate::fromString(index.data(Qt::EditRole).toString(), Qt::ISODate);
        if (!date.isValid())
            date = QDate::currentDate();
        if (dateEdit)
            dateEdit->setDate(date);
    }

    void setModelData(QWidget *editor, QAbstractItemModel *model,
                      const QModelIndex &index) const override
    {
        auto *dateEdit = qobject_cast<QDateEdit *>(editor);
        if (dateEdit)
            model->setData(index, dateEdit->date().toString(Qt::ISODate), Qt::EditRole);
    }

    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                              const QModelIndex &) const override
    {
        editor->setGeometry(option.rect);
    }
};

QString applicationStyleSheet()
{
    return QStringLiteral(R"(
        QWidget {
            color: #0F172A;
            font-family: "Liberation Sans", "DejaVu Sans", sans-serif;
            font-size: 13px;
        }
        QMainWindow, QWidget#ContentArea, QWidget#PageBody, QScrollArea#WelcomeScroll {
            background: #F4F6F8;
        }
        QScrollArea#WelcomeScroll { border: none; }
        QScrollArea#WelcomeScroll > QWidget > QWidget { background: transparent; }
        QScrollArea#RentalScroll { background: transparent; border: none; }
        QScrollArea#RentalScroll > QWidget > QWidget { background: transparent; }

        QFrame#Sidebar {
            background: #0B1220;
            border: none;
        }
        QLabel#BrandTitle {
            color: #FFFFFF;
            font-size: 17px;
            font-weight: 700;
        }
        QLabel#BrandSubtitle {
            color: #94A3B8;
            font-size: 11px;
        }
        QLabel#SidebarSection {
            color: #64748B;
            font-size: 10px;
            font-weight: 700;
        }
        QLabel#SidebarFooter {
            color: #64748B;
            font-size: 11px;
        }
        QTreeWidget#NavTree {
            background: transparent;
            border: none;
            outline: none;
            color: #CBD5E1;
            font-size: 13px;
            show-decoration-selected: 1;
        }
        QTreeWidget#NavTree::item {
            padding: 7px 6px;
            border-radius: 7px;
            margin: 1px 2px;
        }
        QTreeWidget#NavTree::item:hover {
            background: #162033;
        }
        QTreeWidget#NavTree::item:selected {
            background: #0F766E;
            color: #FFFFFF;
        }
        QTreeWidget#NavTree::branch {
            background: transparent;
        }
        QToolButton#SidebarLink {
            color: #94A3B8;
            border: none;
            background: transparent;
            text-align: left;
            padding: 6px 0;
            font-size: 12px;
        }
        QToolButton#SidebarLink:hover { color: #FFFFFF; }

        QLabel#Overline {
            color: #0F766E;
            font-size: 10px;
            font-weight: 700;
        }
        QLabel#PageTitle {
            color: #0F172A;
            font-size: 28px;
            font-weight: 700;
        }
        QLabel#PageSubtitle {
            color: #64748B;
            font-size: 13px;
        }
        QLabel#Pill {
            background: #E8EEF3;
            color: #475569;
            border-radius: 12px;
            padding: 6px 12px;
            font-size: 11px;
            font-weight: 600;
        }
        QFrame#Card {
            background: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 14px;
        }
        QFrame#HeroCard {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                                        stop:0 #0F172A, stop:0.55 #115E59, stop:1 #0D9488);
            border-radius: 18px;
            border: none;
        }
        QLabel#HeroOverline {
            color: #99F6E4;
            font-size: 10px;
            font-weight: 700;
        }
        QLabel#HeroTitle {
            color: #FFFFFF;
            font-size: 28px;
            font-weight: 700;
        }
        QLabel#HeroSubtitle {
            color: #CCFBF1;
            font-size: 13px;
        }
        QPushButton#HeroButton {
            background: #FFFFFF;
            color: #0F172A;
            border: none;
            border-radius: 8px;
            padding: 9px 17px;
            font-weight: 700;
        }
        QPushButton#HeroButton:hover { background: #F0FDFA; }
        QPushButton#HeroGhostButton {
            background: rgba(255, 255, 255, 0.08);
            color: #FFFFFF;
            border: 1px solid rgba(255, 255, 255, 0.45);
            border-radius: 8px;
            padding: 9px 17px;
            font-weight: 600;
        }
        QPushButton#HeroGhostButton:hover { background: rgba(255, 255, 255, 0.16); }

        QLabel#StatValue {
            color: #0F172A;
            font-size: 29px;
            font-weight: 700;
        }
        QLabel#StatLabel {
            color: #64748B;
            font-size: 12px;
        }
        QLabel#CardTitle {
            color: #0F172A;
            font-size: 16px;
            font-weight: 700;
        }
        QLabel#Muted {
            color: #64748B;
            font-size: 12px;
        }
        QLabel#FeatureText {
            color: #334155;
            font-size: 13px;
        }
        QLabel#FeatureCheck {
            color: #0F766E;
            font-size: 14px;
            font-weight: 700;
        }
        QLabel#StatAccent { border-radius: 2px; }

        QPushButton#PrimaryButton {
            background: #0F766E;
            color: #FFFFFF;
            border: none;
            border-radius: 8px;
            padding: 9px 15px;
            font-weight: 600;
        }
        QPushButton#PrimaryButton:hover { background: #0D9488; }
        QPushButton#PrimaryButton:disabled { background: #CBD5E1; color: #F8FAFC; }
        QPushButton#SecondaryButton, QToolButton#SecondaryButton {
            background: #FFFFFF;
            color: #334155;
            border: 1px solid #CBD5E1;
            border-radius: 8px;
            padding: 8px 14px;
            font-weight: 600;
        }
        QPushButton#SecondaryButton:hover, QToolButton#SecondaryButton:hover {
            background: #F8FAFC;
            border-color: #94A3B8;
        }
        QPushButton#SecondaryButton:disabled, QToolButton#SecondaryButton:disabled {
            color: #94A3B8;
            border-color: #E2E8F0;
            background: #F8FAFC;
        }
        QPushButton#DangerButton {
            background: #FFF7F7;
            color: #B91C1C;
            border: 1px solid #FECACA;
            border-radius: 8px;
            padding: 8px 14px;
            font-weight: 600;
        }
        QPushButton#DangerButton:hover { background: #FEF2F2; border-color: #FCA5A5; }
        QPushButton#GhostButton {
            background: transparent;
            color: #64748B;
            border: none;
            border-radius: 8px;
            padding: 8px 12px;
            font-weight: 600;
        }
        QPushButton#GhostButton:hover { background: #F1F5F9; color: #0F172A; }
        QPushButton#GhostButton:disabled { color: #CBD5E1; background: transparent; }

        QLineEdit#SearchEdit {
            background: #F8FAFC;
            border: 1px solid #E2E8F0;
            border-radius: 8px;
            padding: 8px 11px;
            selection-background-color: #99F6E4;
        }
        QLineEdit#SearchEdit:focus {
            background: #FFFFFF;
            border: 1px solid #0F766E;
        }
        QLineEdit, QComboBox, QDateEdit {
            background: #FFFFFF;
            border: 1px solid #CBD5E1;
            border-radius: 7px;
            padding: 7px 9px;
            selection-background-color: #99F6E4;
        }
        QLineEdit:focus, QComboBox:focus, QDateEdit:focus {
            border: 1px solid #0F766E;
        }
        QComboBox::drop-down { border: none; width: 24px; }
        QComboBox QAbstractItemView {
            background: #FFFFFF;
            border: 1px solid #CBD5E1;
            selection-background-color: #CCFBF1;
            selection-color: #0F172A;
            padding: 4px;
        }

        QTableView#DataTable, QTableWidget#SchemaTable {
            background: #FFFFFF;
            alternate-background-color: #FAFCFD;
            border: none;
            gridline-color: #EEF2F6;
            selection-background-color: #CCFBF1;
            selection-color: #0F172A;
            outline: none;
        }
        QTableView#DataTable::item, QTableWidget#SchemaTable::item {
            padding-left: 9px;
            padding-right: 9px;
            border-bottom: 1px solid #F1F5F9;
        }
        QTableView#DataTable::item:selected, QTableWidget#SchemaTable::item:selected {
            background: #CCFBF1;
            color: #0F172A;
        }
        QHeaderView::section {
            background: #F8FAFC;
            color: #475569;
            padding: 8px 9px;
            border: none;
            border-bottom: 1px solid #E2E8F0;
            font-weight: 600;
            font-size: 11px;
        }
        QTableCornerButton::section { background: #F8FAFC; border: none; }

        QLabel#StateDirty {
            color: #B45309;
            font-size: 11px;
            font-weight: 600;
        }
        QLabel#StateClean {
            color: #64748B;
            font-size: 11px;
        }
        QLabel#StatusOk {
            color: #0F766E;
            font-size: 12px;
            font-weight: 600;
        }
        QLabel#StatusError {
            color: #B91C1C;
            font-size: 12px;
            font-weight: 600;
        }
        QLabel#ErrorLabel {
            color: #B91C1C;
            font-size: 12px;
        }

        QPlainTextEdit#SqlView {
            background: #0F172A;
            color: #E2E8F0;
            border: none;
            border-radius: 10px;
            padding: 11px 13px;
            font-family: "DejaVu Sans Mono", "Liberation Mono", monospace;
            font-size: 11px;
            selection-background-color: #0F766E;
        }

        QDialog#Dialog {
            background: #F8FAFC;
        }
        QFrame#DialogCard {
            background: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 14px;
        }
        QLabel#DialogTitle {
            color: #0F172A;
            font-size: 20px;
            font-weight: 700;
        }
        QLabel#DialogSubtitle {
            color: #64748B;
            font-size: 12px;
        }
        QCheckBox { color: #334155; spacing: 8px; }
        QCheckBox::indicator {
            width: 17px;
            height: 17px;
            border: 1px solid #CBD5E1;
            border-radius: 4px;
            background: #FFFFFF;
        }
        QCheckBox::indicator:hover { border-color: #0F766E; }
        QCheckBox::indicator:checked {
            background: #0F766E;
            border: 1px solid #0F766E;
            image: url(:/icons/check.png);
        }

        QScrollBar:vertical {
            background: transparent;
            width: 10px;
            margin: 2px;
        }
        QScrollBar::handle:vertical {
            background: #CBD5E1;
            min-height: 24px;
            border-radius: 4px;
        }
        QScrollBar::handle:vertical:hover { background: #94A3B8; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
        QScrollBar:horizontal {
            background: transparent;
            height: 10px;
            margin: 2px;
        }
        QScrollBar::handle:horizontal {
            background: #CBD5E1;
            min-width: 24px;
            border-radius: 4px;
        }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }

        QMenu {
            background: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 8px;
            padding: 6px;
        }
        QMenu::item {
            padding: 7px 24px 7px 12px;
            border-radius: 6px;
        }
        QMenu::item:selected { background: #F1F5F9; }
        QToolTip {
            background: #0F172A;
            color: #F8FAFC;
            border: none;
            padding: 6px 9px;
            border-radius: 6px;
        }
    )");
}

QString exportSubtitle(int rows, const QString &context)
{
    return QStringLiteral("%1 • %2 • Записей: %3")
        .arg(context,
             QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy HH:mm")),
             QString::number(rows));
}

void settleUi(int rounds = 4)
{
    for (int i = 0; i < rounds; ++i) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 60);
        QThread::msleep(25);
    }
}

QString ensureXlsxExtension(QString path)
{
    if (!path.endsWith(QStringLiteral(".xlsx"), Qt::CaseInsensitive))
        path += QStringLiteral(".xlsx");
    return path;
}

void announceExport(QWidget *parent, const QString &path)
{
    QMessageBox box(parent);
    box.setWindowTitle(QStringLiteral("Экспорт завершён"));
    box.setIcon(QMessageBox::Information);
    box.setText(QStringLiteral("Файл Excel успешно сохранён."));
    box.setInformativeText(QDir::toNativeSeparators(path));
    auto *openButton = box.addButton(QStringLiteral("Открыть файл"), QMessageBox::AcceptRole);
    box.addButton(QStringLiteral("Закрыть"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == openButton)
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

class AddColumnDialog : public QDialog
{
public:
    AddColumnDialog(const QString &table, const QStringList &existing,
                    QWidget *parent = nullptr)
        : QDialog(parent), m_existing(existing)
    {
        setObjectName(QStringLiteral("Dialog"));
        setWindowTitle(QStringLiteral("Добавить поле"));
        setMinimumWidth(500);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(18, 18, 18, 18);
        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("DialogCard"));
        outer->addWidget(card);

        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(24, 22, 24, 22);
        layout->setSpacing(12);

        auto *title = makeLabel(QStringLiteral("Добавить поле в таблицу «%1»")
                                    .arg(tableTitle(table)),
                                QStringLiteral("DialogTitle"));
        layout->addWidget(title);
        auto *subtitle = makeLabel(
            QStringLiteral("Новое поле будет добавлено в конец таблицы. "
                           "Для обязательного поля задайте значение по умолчанию."),
            QStringLiteral("DialogSubtitle"));
        subtitle->setWordWrap(true);
        layout->addWidget(subtitle);
        layout->addSpacing(4);

        auto *form = new QFormLayout;
        form->setSpacing(10);
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        m_name = new QLineEdit;
        m_name->setPlaceholderText(QStringLiteral("например, note"));
        form->addRow(QStringLiteral("Имя поля"), m_name);

        m_type = new QComboBox;
        m_type->addItem(QStringLiteral("TEXT — текст"), QStringLiteral("TEXT"));
        m_type->addItem(QStringLiteral("INTEGER — целое число"), QStringLiteral("INTEGER"));
        m_type->addItem(QStringLiteral("REAL — дробное число"), QStringLiteral("REAL"));
        m_type->addItem(QStringLiteral("NUMERIC — число"), QStringLiteral("NUMERIC"));
        m_type->addItem(QStringLiteral("DATE — дата"), QStringLiteral("DATE"));
        m_type->addItem(QStringLiteral("BOOLEAN — логический"), QStringLiteral("BOOLEAN"));
        form->addRow(QStringLiteral("Тип поля"), m_type);

        m_default = new QLineEdit;
        m_default->setPlaceholderText(QStringLiteral("необязательно"));
        form->addRow(QStringLiteral("По умолчанию"), m_default);

        m_notNull = new QCheckBox(QStringLiteral("Обязательное поле (NOT NULL)"));
        form->addRow(QString(), m_notNull);

        layout->addLayout(form);

        m_error = makeLabel(QString(), QStringLiteral("ErrorLabel"));
        m_error->setWordWrap(true);
        m_error->hide();
        layout->addWidget(m_error);

        auto *buttons = new QDialogButtonBox;
        auto *cancel = buttons->addButton(QStringLiteral("Отмена"),
                                          QDialogButtonBox::RejectRole);
        cancel->setObjectName(QStringLiteral("SecondaryButton"));
        auto *ok = buttons->addButton(QStringLiteral("Добавить"),
                                      QDialogButtonBox::AcceptRole);
        ok->setObjectName(QStringLiteral("PrimaryButton"));
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            if (validate())
                accept();
        });
        layout->addWidget(buttons);

        m_name->setFocus();
    }

    QString columnName() const { return m_name->text().trimmed(); }
    QString columnType() const { return m_type->currentData().toString(); }
    QString defaultValue() const { return m_default->text().trimmed(); }
    bool notNull() const { return m_notNull->isChecked(); }

private:
    bool validate()
    {
        const QString name = columnName();
        static const QRegularExpression identifier(
            QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
        static const QStringList reserved = {
            QStringLiteral("select"), QStringLiteral("from"), QStringLiteral("where"),
            QStringLiteral("table"), QStringLiteral("index"), QStringLiteral("primary"),
            QStringLiteral("key"), QStringLiteral("order"), QStringLiteral("group"),
            QStringLiteral("by"), QStringLiteral("join"), QStringLiteral("on"),
            QStringLiteral("insert"), QStringLiteral("update"), QStringLiteral("delete"),
            QStringLiteral("drop"), QStringLiteral("alter"), QStringLiteral("create")
        };

        QString message;
        if (!identifier.match(name).hasMatch()) {
            message = QStringLiteral(
                "Имя поля должно начинаться с латинской буквы или «_» и "
                "содержать только латинские буквы, цифры и «_».");
        } else if (reserved.contains(name.toLower())) {
            message = QStringLiteral("Это имя является зарезервированным словом SQL.");
        } else {
            for (const QString &existing : m_existing) {
                if (existing.compare(name, Qt::CaseInsensitive) == 0) {
                    message = QStringLiteral("Поле «%1» уже существует.").arg(name);
                    break;
                }
            }
        }
        if (message.isEmpty() && notNull() && defaultValue().isEmpty()) {
            message = QStringLiteral(
                "Для обязательного поля укажите значение по умолчанию: "
                "существующие строки не могут содержать NULL.");
        }

        if (message.isEmpty()) {
            m_error->hide();
            return true;
        }
        m_error->setText(message);
        m_error->show();
        return false;
    }

    QStringList m_existing;
    QLineEdit *m_name = nullptr;
    QComboBox *m_type = nullptr;
    QLineEdit *m_default = nullptr;
    QCheckBox *m_notNull = nullptr;
    QLabel *m_error = nullptr;
};

class DeleteColumnDialog : public QDialog
{
public:
    DeleteColumnDialog(const QString &table, const QVector<ColumnInfo> &columns,
                       QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setObjectName(QStringLiteral("Dialog"));
        setWindowTitle(QStringLiteral("Удалить поле"));
        setMinimumWidth(500);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(18, 18, 18, 18);
        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("DialogCard"));
        outer->addWidget(card);

        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(24, 22, 24, 22);
        layout->setSpacing(12);

        layout->addWidget(makeLabel(QStringLiteral("Удалить поле из таблицы «%1»")
                                        .arg(tableTitle(table)),
                                    QStringLiteral("DialogTitle")));
        auto *subtitle = makeLabel(
            QStringLiteral("Действие необратимо. Данные выбранного столбца будут удалены. "
                           "Операция невозможна, если поле используется индексом или связью."),
            QStringLiteral("DialogSubtitle"));
        subtitle->setWordWrap(true);
        layout->addWidget(subtitle);
        layout->addSpacing(4);

        m_column = new QComboBox;
        for (const ColumnInfo &info : columns) {
            if (info.primaryKey)
                continue;
            m_column->addItem(QStringLiteral("%1  (%2)").arg(info.name, info.type),
                              info.name);
        }
        auto *form = new QFormLayout;
        form->addRow(QStringLiteral("Поле"), m_column);
        layout->addLayout(form);

        auto *warning = makeLabel(
            QStringLiteral("Рекомендуется предварительно экспортировать таблицу в Excel."),
            QStringLiteral("Muted"));
        warning->setWordWrap(true);
        layout->addWidget(warning);

        auto *buttons = new QDialogButtonBox;
        auto *cancel = buttons->addButton(QStringLiteral("Отмена"),
                                          QDialogButtonBox::RejectRole);
        cancel->setObjectName(QStringLiteral("SecondaryButton"));
        auto *ok = buttons->addButton(QStringLiteral("Удалить"),
                                      QDialogButtonBox::AcceptRole);
        ok->setObjectName(QStringLiteral("DangerButton"));
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        layout->addWidget(buttons);
    }

    QString selectedColumn() const { return m_column->currentData().toString(); }

private:
    QComboBox *m_column = nullptr;
};

class RenameColumnDialog : public QDialog
{
public:
    RenameColumnDialog(const QString &table, const QVector<ColumnInfo> &columns,
                       QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setObjectName(QStringLiteral("Dialog"));
        setWindowTitle(QStringLiteral("Переименовать поле"));
        setMinimumWidth(500);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(18, 18, 18, 18);
        auto *card = new QFrame(this);
        card->setObjectName(QStringLiteral("DialogCard"));
        outer->addWidget(card);

        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(24, 22, 24, 22);
        layout->setSpacing(12);

        layout->addWidget(makeLabel(QStringLiteral("Переименовать поле таблицы «%1»")
                                        .arg(tableTitle(table)),
                                    QStringLiteral("DialogTitle")));
        layout->addWidget(makeLabel(
            QStringLiteral("Новое имя сразу отразится в структуре таблицы."),
            QStringLiteral("DialogSubtitle")));
        layout->addSpacing(4);

        m_column = new QComboBox;
        for (const ColumnInfo &info : columns) {
            if (info.primaryKey)
                continue;
            m_column->addItem(QStringLiteral("%1  (%2)").arg(info.name, info.type),
                              info.name);
        }

        m_newName = new QLineEdit;
        m_newName->setPlaceholderText(QStringLiteral("новое_имя"));

        auto *form = new QFormLayout;
        form->setSpacing(10);
        form->addRow(QStringLiteral("Поле"), m_column);
        form->addRow(QStringLiteral("Новое имя"), m_newName);
        layout->addLayout(form);

        m_error = makeLabel(QString(), QStringLiteral("ErrorLabel"));
        m_error->hide();
        layout->addWidget(m_error);

        auto *buttons = new QDialogButtonBox;
        auto *cancel = buttons->addButton(QStringLiteral("Отмена"),
                                          QDialogButtonBox::RejectRole);
        cancel->setObjectName(QStringLiteral("SecondaryButton"));
        auto *ok = buttons->addButton(QStringLiteral("Переименовать"),
                                      QDialogButtonBox::AcceptRole);
        ok->setObjectName(QStringLiteral("PrimaryButton"));
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            static const QRegularExpression identifier(
                QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
            if (!identifier.match(newName()).hasMatch()) {
                m_error->setText(QStringLiteral(
                    "Имя должно начинаться с латинской буквы или «_» и "
                    "содержать только латинские буквы, цифры и «_»."));
                m_error->show();
                return;
            }
            accept();
        });
        layout->addWidget(buttons);
    }

    QString selectedColumn() const { return m_column->currentData().toString(); }
    QString newName() const { return m_newName->text().trimmed(); }

private:
    QComboBox *m_column = nullptr;
    QLineEdit *m_newName = nullptr;
    QLabel *m_error = nullptr;
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    qApp->setStyleSheet(applicationStyleSheet());
    setWindowTitle(QStringLiteral("video_rental — администратор базы данных"));
    setWindowIcon(QIcon(makeLogoPixmap(64)));
    resize(1440, 900);
    setMinimumSize(1180, 560);

    m_lastExportDir = QDir::current().filePath(QStringLiteral("exports"));
    QDir().mkpath(m_lastExportDir);

    m_db = new Database(this);
    QString openError;
    const bool opened = m_db->open(defaultDatabaseConfig(), &openError);

    buildUi();
    refreshWelcome();
    selectNav(QStringLiteral("welcome"), QString());

    if (!opened) {
        QTimer::singleShot(0, this, [this, openError] {
            QMessageBox::critical(
                this, QStringLiteral("Ошибка подключения к PostgreSQL"),
                QStringLiteral("Не удалось открыть базу данных:\n%1")
                    .arg(openError));
        });
    }
}

MainWindow::~MainWindow() = default;

QString MainWindow::databaseDescription() const
{
    return m_db ? m_db->description() : QString();
}

void MainWindow::buildUi()
{
    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("ContentArea"));
    auto *root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    root->addWidget(buildSidebar());

    auto *content = new QWidget(central);
    content->setObjectName(QStringLiteral("ContentArea"));
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    auto *header = new QWidget(content);
    header->setObjectName(QStringLiteral("PageBody"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(34, 25, 34, 15);
    headerLayout->setSpacing(20);

    auto *headerText = new QVBoxLayout;
    headerText->setSpacing(3);
    m_overline = makeLabel(QStringLiteral("ОБЗОР"), QStringLiteral("Overline"));
    m_pageTitle = makeLabel(QStringLiteral("База данных video_rental"),
                            QStringLiteral("PageTitle"));
    m_pageSubtitle = makeLabel(QString(), QStringLiteral("PageSubtitle"));
    m_pageSubtitle->setWordWrap(true);
    m_pageSubtitle->setMaximumWidth(820);
    headerText->addWidget(m_overline);
    headerText->addWidget(m_pageTitle);
    headerText->addWidget(m_pageSubtitle);
    headerLayout->addLayout(headerText, 1);

    m_dbPill = makeLabel(QStringLiteral("PostgreSQL • подключение"), QStringLiteral("Pill"));
    m_dbPill->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_dbPill->setToolTip(m_db ? m_db->description() : QString());
    headerLayout->addWidget(m_dbPill, 0, Qt::AlignTop);

    contentLayout->addWidget(header);

    m_stack = new QStackedWidget(content);
    m_stack->setObjectName(QStringLiteral("PageBody"));
    contentLayout->addWidget(m_stack, 1);

    m_welcomePage = buildWelcomePage();
    m_stack->addWidget(m_welcomePage);

    for (const QString &table : tableNames())
        buildTablePage(table);

    const QVector<QueryDefinition> catalog = queryCatalog();
    for (const QueryDefinition &query : catalog)
        buildQueryPage(query);

    m_rentalPage = new RentalPage(m_db, this);
    m_stack->addWidget(m_rentalPage);
    connect(m_rentalPage, &RentalPage::dataChanged, this, &MainWindow::refreshWelcome);

    root->addWidget(content, 1);
    setCentralWidget(central);

    connect(m_nav, &QTreeWidget::itemSelectionChanged,
            this, &MainWindow::onNavSelectionChanged);
    connect(m_nav, &QTreeWidget::itemClicked, this,
            [](QTreeWidgetItem *item, int) {
                if (item && item->childCount() > 0)
                    item->setExpanded(!item->isExpanded());
            });

    m_nav->expandAll();
}

QWidget *MainWindow::buildSidebar()
{
    auto *sidebar = new QFrame(this);
    sidebar->setObjectName(QStringLiteral("Sidebar"));
    sidebar->setFixedWidth(292);
    auto *layout = new QVBoxLayout(sidebar);
    layout->setContentsMargins(20, 24, 16, 18);
    layout->setSpacing(0);

    auto *brandRow = new QHBoxLayout;
    brandRow->setSpacing(12);
    auto *logo = new QLabel(sidebar);
    logo->setPixmap(makeLogoPixmap(42));
    logo->setFixedSize(42, 42);
    brandRow->addWidget(logo);

    auto *brandText = new QVBoxLayout;
    brandText->setSpacing(1);
    brandText->addWidget(makeLabel(QStringLiteral("VIDEO RENTAL"),
                                   QStringLiteral("BrandTitle")));
    brandText->addWidget(makeLabel(QStringLiteral("Лабораторная работа №7–8"),
                                   QStringLiteral("BrandSubtitle")));
    brandRow->addLayout(brandText, 1);
    layout->addLayout(brandRow);
    layout->addSpacing(24);

    m_nav = new QTreeWidget(sidebar);
    m_nav->setObjectName(QStringLiteral("NavTree"));
    m_nav->setHeaderHidden(true);
    m_nav->setColumnCount(1);
    m_nav->setIndentation(12);
    m_nav->setRootIsDecorated(false);
    m_nav->setExpandsOnDoubleClick(false);
    m_nav->setAnimated(true);
    m_nav->setUniformRowHeights(false);
    m_nav->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_nav->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_nav->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(m_nav, 1);

    auto makeGroup = [this](const QString &title) {
        auto *group = new QTreeWidgetItem(m_nav);
        group->setText(0, title);
        group->setFlags(group->flags() & ~Qt::ItemIsSelectable
                        & ~Qt::ItemIsDragEnabled & ~Qt::ItemIsDropEnabled);
        QFont font = group->font(0);
        font.setPointSizeF(8.0);
        font.setBold(true);
        group->setFont(0, font);
        group->setForeground(0, QBrush(QColor(QStringLiteral("#64748B"))));
        group->setSizeHint(0, QSize(0, 30));
        group->setExpanded(true);
        return group;
    };

    auto addChild = [this](QTreeWidgetItem *group, const QString &kind,
                           const QString &id, const QString &text,
                           const QIcon &icon, const QString &tooltip) {
        auto *item = new QTreeWidgetItem(group);
        item->setText(0, text);
        item->setIcon(0, icon);
        item->setData(0, KindRole, kind);
        item->setData(0, IdRole, id);
        item->setSizeHint(0, QSize(0, 34));
        item->setToolTip(0, tooltip);
        m_navItems.insert(kind + QLatin1Char(':') + id, item);
        return item;
    };

    auto *tablesGroup = makeGroup(QStringLiteral("ТАБЛИЦЫ"));
    for (const QString &table : tableNames()) {
        addChild(tablesGroup, QStringLiteral("table"), table, tableTitle(table),
                 sidebarTableIcon(), tableDescription(table));
    }

    auto *businessGroup = makeGroup(QStringLiteral("БИЗНЕС-ЛОГИКА"));
    addChild(businessGroup, QStringLiteral("rental"), QStringLiteral("rentals"),
             QStringLiteral("Прокат дисков"),
             dotIcon(QColor(QStringLiteral("#F97316"))),
             QStringLiteral("Выдача и возврат дисков, расчёт стоимости и пени"));

    const QVector<QueryDefinition> catalog = queryCatalog();
    QTreeWidgetItem *currentGroup = nullptr;
    QString currentLab;
    for (const QueryDefinition &query : catalog) {
        if (currentLab != query.lab) {
            currentLab = query.lab;
            if (query.lab == QStringLiteral("ЛР5"))
                currentGroup = makeGroup(QStringLiteral("ЗАПРОСЫ ЛР5"));
            else if (query.lab == QStringLiteral("ЛР6"))
                currentGroup = makeGroup(QStringLiteral("ЗАПРОСЫ ЛР6"));
            else
                currentGroup = makeGroup(QStringLiteral("ДОПОЛНИТЕЛЬНО"));
        }
        addChild(currentGroup, QStringLiteral("query"), query.id, query.title,
                 sidebarQueryIcon(query.lab), query.description);
    }

    auto *line = new QFrame(sidebar);
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background: #1E293B; border: none;"));
    layout->addWidget(line);
    layout->addSpacing(12);

    auto *footerTop = makeLabel(QStringLiteral("СЕРВЕР БАЗЫ ДАННЫХ"),
                                QStringLiteral("SidebarSection"));
    layout->addWidget(footerTop);
    layout->addSpacing(4);
    layout->addWidget(makeLabel(
        QStringLiteral("PostgreSQL • %1 таблиц\n%2 сохранённых запросов")
            .arg(tableNames().size())
            .arg(queryCatalog().size()),
        QStringLiteral("SidebarFooter")));
    layout->addSpacing(8);

    auto *about = new QToolButton(sidebar);
    about->setObjectName(QStringLiteral("SidebarLink"));
    about->setText(QStringLiteral("О программе  →"));
    about->setCursor(Qt::PointingHandCursor);
    about->setToolButtonStyle(Qt::ToolButtonTextOnly);
    connect(about, &QToolButton::clicked, this, &MainWindow::showAbout);
    layout->addWidget(about);

    return sidebar;
}

QWidget *MainWindow::buildWelcomePage()
{
    auto *scroll = new QScrollArea;
    scroll->setObjectName(QStringLiteral("WelcomeScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *page = new QWidget;
    page->setObjectName(QStringLiteral("PageBody"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 4);
    layout->setSpacing(18);

    auto *hero = new QFrame(page);
    hero->setObjectName(QStringLiteral("HeroCard"));
    hero->setMinimumHeight(180);
    auto *heroLayout = new QHBoxLayout(hero);
    heroLayout->setContentsMargins(30, 24, 28, 24);
    heroLayout->setSpacing(20);

    auto *heroText = new QVBoxLayout;
    heroText->setSpacing(7);
    heroText->addWidget(makeLabel(QStringLiteral("ПАНЕЛЬ УПРАВЛЕНИЯ"),
                                  QStringLiteral("HeroOverline")));
    heroText->addWidget(makeLabel(QStringLiteral("База данных video_rental"),
                                  QStringLiteral("HeroTitle")));
    auto *heroSubtitle = makeLabel(
        QStringLiteral("Прокат фильмов: таблицы, бизнес-логика выдачи дисков, "
                       "сохранённые SQL-запросы №5–6 и экспорт в Excel."),
        QStringLiteral("HeroSubtitle"));
    heroSubtitle->setWordWrap(true);
    heroSubtitle->setMaximumWidth(650);
    heroText->addWidget(heroSubtitle);
    heroText->addSpacing(8);

    auto *heroButtons = new QHBoxLayout;
    heroButtons->setSpacing(10);
    auto *openFilms = makeButton(QStringLiteral("Открыть таблицу «Фильмы»"),
                                 QStringLiteral("HeroButton"));
    auto *openRentals = makeButton(QStringLiteral("Прокат дисков"),
                                   QStringLiteral("HeroGhostButton"));
    auto *openQueries = makeButton(QStringLiteral("Запросы ЛР6"),
                                   QStringLiteral("HeroGhostButton"));
    connect(openFilms, &QPushButton::clicked, this, [this] {
        selectNav(QStringLiteral("table"), QStringLiteral("film"));
    });
    connect(openRentals, &QPushButton::clicked, this, [this] {
        selectNav(QStringLiteral("rental"), QStringLiteral("rentals"));
    });
    connect(openQueries, &QPushButton::clicked, this, [this] {
        const QVector<QueryDefinition> catalog = queryCatalog();
        for (const QueryDefinition &query : catalog) {
            if (query.lab == QStringLiteral("ЛР6")) {
                selectNav(QStringLiteral("query"), query.id);
                break;
            }
        }
    });
    heroButtons->addWidget(openFilms);
    heroButtons->addWidget(openRentals);
    heroButtons->addWidget(openQueries);
    heroButtons->addStretch();
    heroText->addLayout(heroButtons);
    heroLayout->addLayout(heroText, 1);

    auto *art = new QLabel(hero);
    art->setPixmap(makeHeroArtPixmap(132));
    art->setFixedSize(140, 140);
    art->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(art, 0, Qt::AlignCenter);
    layout->addWidget(hero);

    auto *stats = new QHBoxLayout;
    stats->setSpacing(16);
    auto makeStatCard = [&](const QString &title, const QColor &accent,
                            QLabel *&valueLabel) {
        auto *card = makeCard(page);
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(18, 13, 18, 14);
        cardLayout->setSpacing(2);
        auto *accentLine = new QFrame(card);
        accentLine->setFixedSize(34, 3);
        accentLine->setStyleSheet(QStringLiteral("background: %1; border-radius: 1px;")
                                      .arg(accent.name()));
        cardLayout->addWidget(accentLine);
        cardLayout->addSpacing(7);
        valueLabel = makeLabel(QStringLiteral("—"), QStringLiteral("StatValue"));
        cardLayout->addWidget(valueLabel);
        cardLayout->addWidget(makeLabel(title, QStringLiteral("StatLabel")));
        stats->addWidget(card, 1);
    };

    makeStatCard(QStringLiteral("таблиц в базе"), QColor(QStringLiteral("#0F766E")),
                 m_statTables);
    makeStatCard(QStringLiteral("сохранённых запросов"), QColor(QStringLiteral("#7C3AED")),
                 m_statQueries);
    makeStatCard(QStringLiteral("фильмов в каталоге"), QColor(QStringLiteral("#D97706")),
                 m_statFilms);
    makeStatCard(QStringLiteral("клиентов сервиса"), QColor(QStringLiteral("#0284C7")),
                 m_statClients);
    makeStatCard(QStringLiteral("активных аренд"), QColor(QStringLiteral("#F97316")),
                 m_statRentals);
    layout->addLayout(stats);

    auto *lower = new QHBoxLayout;
    lower->setSpacing(18);

    auto *schemaCard = makeCard(page);
    auto *schemaLayout = new QVBoxLayout(schemaCard);
    schemaLayout->setContentsMargins(20, 17, 20, 16);
    schemaLayout->setSpacing(8);
    auto *schemaHeader = new QHBoxLayout;
    auto *schemaTitles = new QVBoxLayout;
    schemaTitles->setSpacing(2);
    schemaTitles->addWidget(makeLabel(QStringLiteral("Состав базы данных"),
                                      QStringLiteral("CardTitle")));
    m_schemaSummary = makeLabel(QString(), QStringLiteral("Muted"));
    schemaTitles->addWidget(m_schemaSummary);
    schemaHeader->addLayout(schemaTitles);
    schemaHeader->addStretch();
    schemaHeader->addWidget(makeLabel(QStringLiteral("Двойной щелчок — открыть"),
                                      QStringLiteral("Muted")),
                            0, Qt::AlignBottom);
    schemaLayout->addLayout(schemaHeader);

    m_schemaTable = new QTableWidget(schemaCard);
    m_schemaTable->setObjectName(QStringLiteral("SchemaTable"));
    m_schemaTable->setColumnCount(3);
    m_schemaTable->setHorizontalHeaderLabels(
        {QStringLiteral("Таблица"), QStringLiteral("Записей"), QStringLiteral("Полей")});
    m_schemaTable->verticalHeader()->setVisible(false);
    m_schemaTable->setShowGrid(false);
    m_schemaTable->setAlternatingRowColors(true);
    m_schemaTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_schemaTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_schemaTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_schemaTable->setFocusPolicy(Qt::NoFocus);
    m_schemaTable->horizontalHeader()->setHighlightSections(false);
    m_schemaTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_schemaTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_schemaTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_schemaTable->verticalHeader()->setDefaultSectionSize(34);
    m_schemaTable->setFixedHeight(342);
    connect(m_schemaTable, &QTableWidget::cellDoubleClicked, this,
            [this](int row, int) {
                auto *item = m_schemaTable->item(row, 0);
                if (!item)
                    return;
                const QString table = item->data(TableNameRole).toString();
                if (!table.isEmpty())
                    selectNav(QStringLiteral("table"), table);
            });
    schemaLayout->addWidget(m_schemaTable);
    lower->addWidget(schemaCard, 2);

    auto *featuresCard = makeCard(page);
    featuresCard->setMinimumWidth(330);
    auto *featuresLayout = new QVBoxLayout(featuresCard);
    featuresLayout->setContentsMargins(22, 18, 22, 18);
    featuresLayout->setSpacing(9);
    featuresLayout->addWidget(makeLabel(QStringLiteral("Возможности приложения"),
                                        QStringLiteral("CardTitle")));
    featuresLayout->addSpacing(2);

    const QStringList features = {
        QStringLiteral("Просмотр, поиск и редактирование записей"),
        QStringLiteral("Добавление и удаление строк"),
        QStringLiteral("Добавление, переименование и удаление полей"),
        QStringLiteral("Бизнес-логика: выдача и возврат дисков"),
        QStringLiteral("12 запросов из ЛР5–ЛР6 и 3 дополнительных"),
        QStringLiteral("Экспорт таблиц и результатов в .xlsx"),
        QStringLiteral("SQL-запросы только для просмотра")
    };
    for (const QString &feature : features) {
        auto *row = new QHBoxLayout;
        row->setSpacing(9);
        auto *check = makeLabel(QStringLiteral("✓"), QStringLiteral("FeatureCheck"));
        check->setFixedWidth(16);
        row->addWidget(check, 0, Qt::AlignTop);
        auto *text = makeLabel(feature, QStringLiteral("FeatureText"));
        text->setWordWrap(true);
        row->addWidget(text, 1);
        featuresLayout->addLayout(row);
    }
    featuresLayout->addStretch();
    auto *note = makeLabel(
        QStringLiteral("Данные хранятся в PostgreSQL. Все изменения сразу "
                       "сохраняются на сервере; перед экспериментами можно "
                       "экспортировать таблицу."),
        QStringLiteral("Muted"));
    note->setWordWrap(true);
    featuresLayout->addWidget(note);
    lower->addWidget(featuresCard, 1);

    layout->addLayout(lower);
    layout->addStretch();

    scroll->setWidget(page);
    return scroll;
}

void MainWindow::buildTablePage(const QString &table)
{
    TablePage page;
    page.table = table;

    auto *widget = new QWidget;
    widget->setObjectName(QStringLiteral("PageBody"));
    auto *outer = new QVBoxLayout(widget);
    outer->setContentsMargins(0, 0, 0, 2);
    outer->setSpacing(0);

    auto *card = makeCard(widget);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 12);
    cardLayout->setSpacing(12);

    auto *toolbar = new QHBoxLayout;
    toolbar->setSpacing(8);

    auto *addButton = makeButton(QStringLiteral("+  Добавить запись"),
                                 QStringLiteral("PrimaryButton"), card);
    auto *deleteButton = makeButton(QStringLiteral("Удалить"),
                                    QStringLiteral("DangerButton"), card);
    auto *saveButton = makeButton(QStringLiteral("Сохранить"),
                                  QStringLiteral("PrimaryButton"), card);
    auto *cancelButton = makeButton(QStringLiteral("Отменить"),
                                    QStringLiteral("GhostButton"), card);
    saveButton->setEnabled(false);
    cancelButton->setEnabled(false);

    toolbar->addWidget(addButton);
    toolbar->addWidget(deleteButton);
    toolbar->addSpacing(2);
    toolbar->addWidget(saveButton);
    toolbar->addWidget(cancelButton);
    toolbar->addStretch();

    auto *search = new QLineEdit(card);
    search->setObjectName(QStringLiteral("SearchEdit"));
    search->setPlaceholderText(QStringLiteral("Поиск по таблице…"));
    search->setClearButtonEnabled(true);
    search->setFixedWidth(235);
    toolbar->addWidget(search);

    auto *fieldsButton = new QToolButton(card);
    fieldsButton->setObjectName(QStringLiteral("SecondaryButton"));
    fieldsButton->setText(QStringLiteral("Поля  ▾"));
    fieldsButton->setCursor(Qt::PointingHandCursor);
    fieldsButton->setPopupMode(QToolButton::InstantPopup);
    auto *fieldsMenu = new QMenu(fieldsButton);
    auto *addField = fieldsMenu->addAction(QStringLiteral("Добавить поле…"));
    auto *renameField = fieldsMenu->addAction(QStringLiteral("Переименовать поле…"));
    auto *dropField = fieldsMenu->addAction(QStringLiteral("Удалить поле…"));
    fieldsButton->setMenu(fieldsMenu);
    connect(addField, &QAction::triggered, this,
            [this, table] { showAddColumnDialog(table); });
    connect(renameField, &QAction::triggered, this,
            [this, table] { showRenameColumnDialog(table); });
    connect(dropField, &QAction::triggered, this,
            [this, table] { showDeleteColumnDialog(table); });
    toolbar->addWidget(fieldsButton);

    auto *exportButton = makeButton(QStringLiteral("Экспорт .xlsx"),
                                    QStringLiteral("SecondaryButton"), card);
    toolbar->addWidget(exportButton);
    cardLayout->addLayout(toolbar);

    auto *model = new QSqlTableModel(this, m_db->handle());
    model->setTable(table);
    model->setEditStrategy(QSqlTableModel::OnManualSubmit);
    model->select();
    applyTableHeaders(model, table);

    auto *proxy = new QSortFilterProxyModel(this);
    proxy->setSourceModel(model);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy->setFilterKeyColumn(-1);

    auto *view = makeDataTable(card);
    view->setModel(proxy);
    view->setSortingEnabled(true);
    view->sortByColumn(0, Qt::AscendingOrder);
    view->horizontalHeader()->setSectionsMovable(false);
    view->setMinimumHeight(200);

    if (table == QStringLiteral("account")) {
        const QSqlRecord record = model->record();
        const int dateColumn = record.indexOf(QStringLiteral("registration_date"));
        if (dateColumn >= 0)
            view->setItemDelegateForColumn(dateColumn, new DateDelegate(view));
    }
    cardLayout->addWidget(view, 1);

    auto *footer = new QHBoxLayout;
    footer->setSpacing(10);
    auto *records = makeLabel(QString(), QStringLiteral("Muted"));
    auto *state = makeLabel(QStringLiteral("Все изменения сохранены"),
                            QStringLiteral("StateClean"));
    footer->addWidget(records);
    footer->addStretch();
    footer->addWidget(state);
    footer->addWidget(makeLabel(QStringLiteral("Двойной щелчок — редактирование"),
                                QStringLiteral("Muted")));
    cardLayout->addLayout(footer);

    outer->addWidget(card);
    widget->setLayout(outer);

    page.page = widget;
    page.model = model;
    page.proxy = proxy;
    page.view = view;
    page.search = search;
    page.recordsLabel = records;
    page.stateLabel = state;
    page.saveButton = saveButton;
    page.cancelButton = cancelButton;

    m_tablePages.insert(table, page);
    m_stack->addWidget(widget);

    connect(addButton, &QPushButton::clicked, this,
            [this, table] { addRecord(m_tablePages[table]); });
    connect(deleteButton, &QPushButton::clicked, this,
            [this, table] { deleteRecords(m_tablePages[table]); });
    connect(saveButton, &QPushButton::clicked, this,
            [this, table] { saveTable(m_tablePages[table]); });
    connect(cancelButton, &QPushButton::clicked, this,
            [this, table] { cancelTableChanges(m_tablePages[table]); });
    connect(exportButton, &QPushButton::clicked, this,
            [this, table] { exportTable(table); });
    connect(search, &QLineEdit::textChanged, this,
            [this, table](const QString &text) {
                filterTable(m_tablePages[table], text);
            });

    auto touchState = [this, table] {
        if (m_tablePages.contains(table))
            updateTableState(m_tablePages[table]);
    };
    connect(model, &QSqlTableModel::dataChanged, this, touchState);
    connect(model, &QSqlTableModel::rowsInserted, this, touchState);
    connect(model, &QSqlTableModel::rowsRemoved, this, touchState);

    view->resizeColumnsToContents();
    resizeDataColumns(view);
    updateTableState(page);
}

void MainWindow::buildQueryPage(const QueryDefinition &query)
{
    QueryPage page;
    page.id = query.id;

    auto *widget = new QWidget;
    widget->setObjectName(QStringLiteral("PageBody"));
    auto *outer = new QVBoxLayout(widget);
    outer->setContentsMargins(0, 0, 0, 2);
    outer->setSpacing(14);

    auto *infoCard = makeCard(widget);
    auto *infoLayout = new QVBoxLayout(infoCard);
    infoLayout->setContentsMargins(20, 16, 20, 15);
    infoLayout->setSpacing(9);

    auto *sqlTitleRow = new QHBoxLayout;
    auto *sqlTitle = makeLabel(QStringLiteral("SQL-ЗАПРОС • ТОЛЬКО ДЛЯ ПРОСМОТРА"),
                               QStringLiteral("Overline"));
    sqlTitleRow->addWidget(sqlTitle);
    sqlTitleRow->addStretch();
    sqlTitleRow->addWidget(makeLabel(
        QStringLiteral("%1 • %2").arg(query.lab, query.id),
        QStringLiteral("Muted")));
    infoLayout->addLayout(sqlTitleRow);

    auto *sqlView = new QPlainTextEdit(infoCard);
    sqlView->setObjectName(QStringLiteral("SqlView"));
    sqlView->setReadOnly(true);
    sqlView->setPlainText(query.sql);
    const int sqlLines = query.sql.count(QLatin1Char('\n')) + 1;
    sqlView->setFixedHeight(qBound(150, 32 + sqlLines * 15, 238));
    sqlView->setLineWrapMode(QPlainTextEdit::NoWrap);
    sqlView->setTextInteractionFlags(Qt::TextSelectableByMouse
                                     | Qt::TextSelectableByKeyboard);
    infoLayout->addWidget(sqlView);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(9);
    auto *runButton = makeButton(QStringLiteral("Выполнить"),
                                 QStringLiteral("PrimaryButton"), infoCard);
    auto *exportButton = makeButton(QStringLiteral("Экспорт .xlsx"),
                                    QStringLiteral("SecondaryButton"), infoCard);
    auto *status = makeLabel(QStringLiteral("Запрос ещё не выполнялся"),
                             QStringLiteral("StatusOk"));
    actions->addWidget(runButton);
    actions->addWidget(exportButton);
    actions->addSpacing(6);
    actions->addWidget(status);
    actions->addStretch();
    infoLayout->addLayout(actions);
    outer->addWidget(infoCard);

    auto *resultCard = makeCard(widget);
    auto *resultLayout = new QVBoxLayout(resultCard);
    resultLayout->setContentsMargins(16, 13, 16, 12);
    resultLayout->setSpacing(9);

    auto *resultHeader = new QHBoxLayout;
    resultHeader->addWidget(makeLabel(QStringLiteral("Результат запроса"),
                                      QStringLiteral("CardTitle")));
    resultHeader->addStretch();
    auto *rowsLabel = makeLabel(QStringLiteral("Строк: —"), QStringLiteral("Muted"));
    resultHeader->addWidget(rowsLabel);
    resultLayout->addLayout(resultHeader);

    auto *model = new QSqlQueryModel(this);
    auto *view = makeDataTable(resultCard);
    view->setModel(model);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setMinimumHeight(140);
    resultLayout->addWidget(view, 1);

    outer->addWidget(resultCard, 1);
    widget->setLayout(outer);

    page.page = widget;
    page.model = model;
    page.view = view;
    page.statusLabel = status;
    page.rowsLabel = rowsLabel;
    page.sqlView = sqlView;
    page.runButton = runButton;
    page.exportButton = exportButton;

    m_queryPages.insert(query.id, page);
    m_stack->addWidget(widget);

    connect(runButton, &QPushButton::clicked, this,
            [this, id = query.id] { runQuery(m_queryPages[id]); });
    connect(exportButton, &QPushButton::clicked, this,
            [this, id = query.id] { exportQuery(id); });
}

void MainWindow::refreshWelcome()
{
    if (!m_db)
        return;

    const int tables = tableNames().size();
    const int queries = queryCatalog().size();
    const qlonglong films = m_db->rowCount(QStringLiteral("film"));
    const qlonglong clients = m_db->rowCount(QStringLiteral("client"));
    qlonglong activeRentals = -1;
    QSqlQuery rentalCount(m_db->handle());
    if (rentalCount.exec(QStringLiteral(
            "SELECT COUNT(*) FROM disk_client WHERE return_date IS NULL"))
        && rentalCount.next()) {
        activeRentals = rentalCount.value(0).toLongLong();
    }
    m_statTables->setText(QString::number(tables));
    m_statQueries->setText(QString::number(queries));
    m_statFilms->setText(films >= 0 ? QString::number(films) : QStringLiteral("—"));
    m_statClients->setText(clients >= 0 ? QString::number(clients) : QStringLiteral("—"));
    m_statRentals->setText(activeRentals >= 0 ? QString::number(activeRentals)
                                              : QStringLiteral("—"));

    qlonglong totalRecords = 0;
    int existingTables = 0;
    if (m_schemaTable) {
        m_schemaTable->setRowCount(0);
        for (const QString &table : tableNames()) {
            const qlonglong count = m_db->rowCount(table);
            const QVector<ColumnInfo> columns = m_db->columns(table);
            if (count < 0 || columns.isEmpty())
                continue;
            totalRecords += count;
            ++existingTables;

            const int row = m_schemaTable->rowCount();
            m_schemaTable->insertRow(row);
            auto *nameItem = new QTableWidgetItem(tableTitle(table));
            nameItem->setData(TableNameRole, table);
            nameItem->setData(Qt::ToolTipRole, tableDescription(table));
            auto *countItem = new QTableWidgetItem(QString::number(count));
            countItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            auto *fieldsItem = new QTableWidgetItem(QString::number(columns.size()));
            fieldsItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_schemaTable->setItem(row, 0, nameItem);
            m_schemaTable->setItem(row, 1, countItem);
            m_schemaTable->setItem(row, 2, fieldsItem);
        }
    }

    if (m_schemaSummary) {
        m_schemaSummary->setText(
            QStringLiteral("%1 таблиц • %2 записей").arg(existingTables).arg(totalRecords));
    }
    if (m_dbPill && m_db) {
        m_dbPill->setText(QStringLiteral("PostgreSQL • %1 записей").arg(totalRecords));
        m_dbPill->setToolTip(m_db->description());
    }
}

void MainWindow::updateHeader(const QString &kind, const QString &id)
{
    if (kind == QStringLiteral("table")) {
        m_overline->setText(QStringLiteral("ТАБЛИЦА • %1").arg(id.toUpper()));
        m_pageTitle->setText(tableTitle(id));
        m_pageSubtitle->setText(tableDescription(id));
        return;
    }
    if (kind == QStringLiteral("query")) {
        const QueryDefinition *query = findQuery(id);
        if (query) {
            m_overline->setText(QStringLiteral("%1 • СОХРАНЁННЫЙ ЗАПРОС").arg(query->lab));
            m_pageTitle->setText(query->title);
            m_pageSubtitle->setText(query->description);
            return;
        }
    }
    if (kind == QStringLiteral("rental")) {
        m_overline->setText(QStringLiteral("БИЗНЕС-ПРОЦЕСС • ПРОКАТ"));
        m_pageTitle->setText(QStringLiteral("Выдача и возврат дисков"));
        m_pageSubtitle->setText(
            QStringLiteral("Проверка учётной записи и лимита тарифа, доступности "
                           "диска, расчёт стоимости аренды и пени за просрочку."));
        return;
    }
    m_overline->setText(QStringLiteral("ОБЗОР"));
    m_pageTitle->setText(QStringLiteral("База данных video_rental"));
    m_pageSubtitle->setText(
        QStringLiteral("Панель управления базой проката фильмов PostgreSQL: "
                       "таблицы, бизнес-логика, сохранённые запросы и экспорт в Excel."));
}

void MainWindow::navigate(const QString &kind, const QString &id)
{
    if (kind == QStringLiteral("table")) {
        auto it = m_tablePages.constFind(id);
        if (it == m_tablePages.constEnd())
            return;
        m_currentKind = kind;
        m_currentId = id;
        updateHeader(kind, id);
        m_stack->setCurrentWidget(it->page);
        openTablePage(const_cast<TablePage &>(*it));
        return;
    }
    if (kind == QStringLiteral("query")) {
        auto it = m_queryPages.constFind(id);
        if (it == m_queryPages.constEnd())
            return;
        m_currentKind = kind;
        m_currentId = id;
        updateHeader(kind, id);
        m_stack->setCurrentWidget(it->page);
        openQueryPage(const_cast<QueryPage &>(*it));
        return;
    }
    if (kind == QStringLiteral("rental") && m_rentalPage) {
        m_currentKind = kind;
        m_currentId = id;
        updateHeader(kind, id);
        m_rentalPage->refresh();
        m_stack->setCurrentWidget(m_rentalPage);
        return;
    }

    m_currentKind = QStringLiteral("welcome");
    m_currentId.clear();
    updateHeader(QStringLiteral("welcome"), QString());
    m_stack->setCurrentWidget(m_welcomePage);
    refreshWelcome();
}

void MainWindow::selectNav(const QString &kind, const QString &id)
{
    if (kind == QStringLiteral("welcome")) {
        const QSignalBlocker blocker(m_nav);
        m_nav->clearSelection();
        m_nav->setCurrentItem(nullptr);
        navigate(kind, id);
        return;
    }

    const QString key = kind + QLatin1Char(':') + id;
    auto it = m_navItems.constFind(key);
    if (it == m_navItems.constEnd()) {
        navigate(kind, id);
        return;
    }

    m_syncingNav = true;
    m_nav->setCurrentItem(*it);
    m_nav->scrollToItem(*it, QAbstractItemView::PositionAtCenter);
    m_syncingNav = false;
    navigate(kind, id);
}

void MainWindow::onNavSelectionChanged()
{
    if (m_syncingNav)
        return;
    QTreeWidgetItem *item = m_nav->currentItem();
    if (!item)
        return;
    const QString kind = item->data(0, KindRole).toString();
    const QString id = item->data(0, IdRole).toString();
    if (!kind.isEmpty() && !id.isEmpty())
        navigate(kind, id);
}

void MainWindow::openTablePage(TablePage &page)
{
    if (!page.model)
        return;
    if (!page.model->isDirty()) {
        page.model->select();
        if (page.model->lastError().isValid())
            showStatusMessage(page.model->lastError().text(), true);
        applyTableHeaders(page.model, page.table);
        resizeDataColumns(page.view);
    }
    filterTable(page, page.search ? page.search->text() : QString());
    updateTableState(page);
}

void MainWindow::updateTableState(TablePage &page)
{
    if (!page.model)
        return;
    const bool dirty = page.model->isDirty();
    page.saveButton->setEnabled(dirty);
    page.cancelButton->setEnabled(dirty);
    page.stateLabel->setObjectName(dirty ? QStringLiteral("StateDirty")
                                         : QStringLiteral("StateClean"));
    page.stateLabel->setText(dirty
        ? QStringLiteral("●  Есть несохранённые изменения")
        : QStringLiteral("Все изменения сохранены"));
    repolish(page.stateLabel);

    const int total = page.model->rowCount();
    const int shown = page.proxy ? page.proxy->rowCount() : total;
    if (page.search && !page.search->text().trimmed().isEmpty())
        page.recordsLabel->setText(QStringLiteral("Найдено: %1 из %2").arg(shown).arg(total));
    else
        page.recordsLabel->setText(QStringLiteral("Записей: %1").arg(total));
}

void MainWindow::addRecord(TablePage &page)
{
    if (!page.model)
        return;
    if (!page.search->text().isEmpty())
        page.search->clear();

    const int row = page.model->rowCount();
    if (!page.model->insertRow(row)) {
        showStatusMessage(page.model->lastError().text(), true);
        return;
    }

    int targetColumn = 0;
    const QVector<ColumnInfo> columns = m_db->columns(page.table);
    for (int i = 0; i < columns.size(); ++i) {
        if (columns.at(i).primaryKey && columns.at(i).autoIncrement)
            continue;
        targetColumn = i;
        break;
    }

    const QModelIndex sourceIndex = page.model->index(row, targetColumn);
    const QModelIndex proxyIndex = page.proxy->mapFromSource(sourceIndex);
    if (proxyIndex.isValid()) {
        page.view->setCurrentIndex(proxyIndex);
        page.view->scrollTo(proxyIndex);
        page.view->edit(proxyIndex);
    }
    updateTableState(page);
}

void MainWindow::deleteRecords(TablePage &page)
{
    if (!page.model)
        return;

    QModelIndexList selected = page.view->selectionModel()->selectedRows();
    if (selected.isEmpty() && page.view->currentIndex().isValid())
        selected.append(page.view->currentIndex());

    if (selected.isEmpty()) {
        showStatusMessage(QStringLiteral("Сначала выберите запись для удаления."));
        return;
    }

    if (QMessageBox::question(
            this, QStringLiteral("Удаление записей"),
            QStringLiteral("Удалить выбранные записи (%1)?\n"
                           "Связанные записи могут быть защищены внешними ключами.")
                .arg(selected.size()),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }

    QVector<int> rows;
    for (const QModelIndex &index : selected)
        rows.append(page.proxy->mapToSource(index).row());
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    rows.erase(std::unique(rows.begin(), rows.end()), rows.end());

    for (int row : rows)
        page.model->removeRow(row);

    if (!page.model->submitAll()) {
        QMessageBox::warning(this, QStringLiteral("Не удалось удалить записи"),
                             page.model->lastError().text());
        updateTableState(page);
        return;
    }

    page.model->select();
    applyTableHeaders(page.model, page.table);
    resizeDataColumns(page.view);
    filterTable(page, page.search->text());
    updateTableState(page);
    refreshWelcome();
}

void MainWindow::saveTable(TablePage &page)
{
    if (!page.model)
        return;
    if (!page.model->submitAll()) {
        QMessageBox::warning(this, QStringLiteral("Не удалось сохранить изменения"),
                             page.model->lastError().text());
        updateTableState(page);
        return;
    }
    page.model->select();
    applyTableHeaders(page.model, page.table);
    resizeDataColumns(page.view);
    filterTable(page, page.search->text());
    updateTableState(page);
    refreshWelcome();
    showStatusMessage(QStringLiteral("Изменения сохранены."));
}

void MainWindow::cancelTableChanges(TablePage &page)
{
    if (!page.model)
        return;
    if (QMessageBox::question(
            this, QStringLiteral("Отменить изменения"),
            QStringLiteral("Отменить все несохранённые изменения в таблице «%1»?")
                .arg(tableTitle(page.table)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }
    page.model->revertAll();
    page.model->select();
    applyTableHeaders(page.model, page.table);
    filterTable(page, page.search->text());
    updateTableState(page);
}

void MainWindow::filterTable(TablePage &page, const QString &text)
{
    if (!page.proxy)
        return;
    page.proxy->setFilterFixedString(text.trimmed());
    updateTableState(page);
}

void MainWindow::showAddColumnDialog(const QString &table)
{
    auto pageIt = m_tablePages.find(table);
    if (pageIt != m_tablePages.end() && pageIt->model->isDirty()) {
        if (QMessageBox::question(
                this, QStringLiteral("Несохранённые изменения"),
                QStringLiteral("Перед изменением структуры нужно отменить "
                               "несохранённые изменения. Продолжить?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes) {
            return;
        }
        pageIt->model->revertAll();
    }

    QStringList existing;
    for (const ColumnInfo &info : m_db->columns(table))
        existing.append(info.name);

    AddColumnDialog dialog(table, existing, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    QString error;
    if (!m_db->addColumn(table, dialog.columnName(), dialog.columnType(),
                         dialog.notNull(), dialog.defaultValue(), &error)) {
        QMessageBox::warning(this, QStringLiteral("Не удалось добавить поле"), error);
        return;
    }
    refreshTableAfterSchemaChange(table);
    QMessageBox::information(this, QStringLiteral("Поле добавлено"),
                             QStringLiteral("Поле «%1» добавлено в таблицу «%2».")
                                 .arg(dialog.columnName(), tableTitle(table)));
}

void MainWindow::showDeleteColumnDialog(const QString &table)
{
    auto pageIt = m_tablePages.find(table);
    if (pageIt != m_tablePages.end() && pageIt->model->isDirty()) {
        if (QMessageBox::question(
                this, QStringLiteral("Несохранённые изменения"),
                QStringLiteral("Перед изменением структуры нужно отменить "
                               "несохранённые изменения. Продолжить?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes) {
            return;
        }
        pageIt->model->revertAll();
    }

    const QVector<ColumnInfo> columns = m_db->columns(table);
    int removable = 0;
    for (const ColumnInfo &info : columns) {
        if (!info.primaryKey)
            ++removable;
    }
    if (removable == 0) {
        QMessageBox::information(this, QStringLiteral("Нет доступных полей"),
                                 QStringLiteral("В таблице нет полей, которые можно удалить."));
        return;
    }

    DeleteColumnDialog dialog(table, columns, this);
    if (dialog.exec() != QDialog::Accepted || dialog.selectedColumn().isEmpty())
        return;

    if (QMessageBox::question(
            this, QStringLiteral("Подтверждение удаления"),
            QStringLiteral("Удалить поле «%1» из таблицы «%2»? Данные будут потеряны.")
                .arg(dialog.selectedColumn(), tableTitle(table)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        != QMessageBox::Yes) {
        return;
    }

    QString error;
    if (!m_db->dropColumn(table, dialog.selectedColumn(), &error)) {
        QMessageBox::warning(this, QStringLiteral("Не удалось удалить поле"), error);
        return;
    }
    refreshTableAfterSchemaChange(table);
    QMessageBox::information(this, QStringLiteral("Поле удалено"),
                             QStringLiteral("Поле «%1» удалено.")
                                 .arg(dialog.selectedColumn()));
}

void MainWindow::showRenameColumnDialog(const QString &table)
{
    auto pageIt = m_tablePages.find(table);
    if (pageIt != m_tablePages.end() && pageIt->model->isDirty()) {
        if (QMessageBox::question(
                this, QStringLiteral("Несохранённые изменения"),
                QStringLiteral("Перед изменением структуры нужно отменить "
                               "несохранённые изменения. Продолжить?"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
            != QMessageBox::Yes) {
            return;
        }
        pageIt->model->revertAll();
    }

    const QVector<ColumnInfo> columns = m_db->columns(table);
    RenameColumnDialog dialog(table, columns, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    if (dialog.selectedColumn().isEmpty() || dialog.newName().isEmpty())
        return;
    if (dialog.selectedColumn() == dialog.newName())
        return;

    QString error;
    if (!m_db->renameColumn(table, dialog.selectedColumn(), dialog.newName(), &error)) {
        QMessageBox::warning(this, QStringLiteral("Не удалось переименовать поле"), error);
        return;
    }
    refreshTableAfterSchemaChange(table);
    QMessageBox::information(
        this, QStringLiteral("Поле переименовано"),
        QStringLiteral("Поле «%1» переименовано в «%2».")
            .arg(dialog.selectedColumn(), dialog.newName()));
}

void MainWindow::refreshTableAfterSchemaChange(const QString &table)
{
    auto it = m_tablePages.find(table);
    if (it != m_tablePages.end()) {
        it->model->select();
        applyTableHeaders(it->model, table);
        resizeDataColumns(it->view);
        filterTable(*it, it->search->text());
        updateTableState(*it);
    }
    refreshWelcome();
}

void MainWindow::openQueryPage(QueryPage &page)
{
    runQuery(page);
}

void MainWindow::runQuery(QueryPage &page)
{
    const QueryDefinition *definition = findQuery(page.id);
    if (!definition || !page.model) {
        return;
    }

    page.statusLabel->setObjectName(QStringLiteral("StatusOk"));
    QElapsedTimer timer;
    timer.start();

    page.model->setQuery(definition->sql, m_db->handle());
    if (page.model->lastError().isValid()) {
        page.statusLabel->setObjectName(QStringLiteral("StatusError"));
        page.statusLabel->setText(QStringLiteral("Ошибка выполнения запроса"));
        page.statusLabel->setToolTip(page.model->lastError().text());
        page.rowsLabel->setText(QStringLiteral("Строк: —"));
        page.exportButton->setEnabled(false);
        repolish(page.statusLabel);
        return;
    }

    while (page.model->canFetchMore())
        page.model->fetchMore();

    for (int i = 0; i < definition->headers.size(); ++i)
        page.model->setHeaderData(i, Qt::Horizontal, definition->headers.at(i));

    const int rows = page.model->rowCount();
    page.rowsLabel->setText(QStringLiteral("Строк: %1").arg(rows));
    page.exportButton->setEnabled(page.model->columnCount() > 0);
    page.statusLabel->setText(QStringLiteral("Выполнено за %1 мс")
                                  .arg(timer.elapsed()));
    page.statusLabel->setToolTip(QString());
    repolish(page.statusLabel);
    resizeDataColumns(page.view, 360);
}

void MainWindow::exportTable(const QString &table)
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт таблицы в Excel"),
        defaultExportPath(QStringLiteral("video_rental_") + table),
        QStringLiteral("Книга Excel (*.xlsx)"));
    if (path.isEmpty())
        return;

    const QString target = ensureXlsxExtension(path);
    m_lastExportDir = QFileInfo(target).absolutePath();
    QString error;
    if (!exportCurrentView(target, &error)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка экспорта"), error);
        return;
    }
    announceExport(this, target);
}

void MainWindow::exportQuery(const QString &queryId)
{
    const QueryDefinition *query = findQuery(queryId);
    if (!query)
        return;

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Экспорт результата запроса в Excel"),
        defaultExportPath(QStringLiteral("video_rental_query_") + queryId),
        QStringLiteral("Книга Excel (*.xlsx)"));
    if (path.isEmpty())
        return;

    const QString target = ensureXlsxExtension(path);
    m_lastExportDir = QFileInfo(target).absolutePath();
    QString error;
    if (!exportCurrentView(target, &error)) {
        QMessageBox::warning(this, QStringLiteral("Ошибка экспорта"), error);
        return;
    }
    announceExport(this, target);
}

bool MainWindow::exportCurrentView(const QString &path, QString *error)
{
    if (m_currentKind == QStringLiteral("table")) {
        auto it = m_tablePages.constFind(m_currentId);
        if (it == m_tablePages.constEnd()) {
            if (error)
                *error = QStringLiteral("Таблица не открыта.");
            return false;
        }
        const int rows = it->proxy ? it->proxy->rowCount() : it->model->rowCount();
        const QString title = QStringLiteral("video_rental");
        const QString subtitle = exportSubtitle(
            rows, QStringLiteral("Таблица «%1» • база данных video_rental")
                      .arg(tableTitle(m_currentId)));
        return XlsxWriter::writeModel(path, it->proxy, tableSheetName(m_currentId),
                                      title, subtitle, error);
    }

    if (m_currentKind == QStringLiteral("query")) {
        auto it = m_queryPages.constFind(m_currentId);
        const QueryDefinition *query = findQuery(m_currentId);
        if (it == m_queryPages.constEnd() || !query) {
            if (error)
                *error = QStringLiteral("Запрос не открыт.");
            return false;
        }
        if (it->model->columnCount() == 0)
            runQuery(const_cast<QueryPage &>(*it));
        const QString title = QStringLiteral("video_rental");
        const QString subtitle = exportSubtitle(
            it->model->rowCount(),
            QStringLiteral("Запрос %1 «%2» • %3")
                .arg(query->id, query->title, queryLabTitle(query->lab)));
        return XlsxWriter::writeModel(path, it->model, query->title, title,
                                      subtitle, error);
    }

    if (error)
        *error = QStringLiteral("Нет активной таблицы или выборки для экспорта.");
    return false;
}

QString MainWindow::defaultExportPath(const QString &prefix) const
{
    QDir dir(m_lastExportDir);
    if (!dir.exists())
        dir = QDir(QDir::current().filePath(QStringLiteral("exports")));
    QDir().mkpath(dir.absolutePath());
    QString safe = prefix;
    safe.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_\\-]+")),
                 QStringLiteral("_"));
    const QString date = QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd"));
    return dir.filePath(QStringLiteral("%1_%2.xlsx").arg(safe, date));
}

void MainWindow::showAbout()
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("Dialog"));
    dialog.setWindowTitle(QStringLiteral("О программе"));
    dialog.setMinimumWidth(540);

    auto *outer = new QVBoxLayout(&dialog);
    outer->setContentsMargins(18, 18, 18, 18);
    auto *card = new QFrame(&dialog);
    card->setObjectName(QStringLiteral("DialogCard"));
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(26, 24, 26, 24);
    layout->setSpacing(10);

    auto *top = new QHBoxLayout;
    auto *logo = new QLabel(card);
    logo->setPixmap(makeLogoPixmap(54));
    logo->setFixedSize(54, 54);
    top->addWidget(logo);
    auto *titles = new QVBoxLayout;
    titles->setSpacing(2);
    titles->addWidget(makeLabel(QStringLiteral("video_rental Admin"),
                                QStringLiteral("DialogTitle")));
    titles->addWidget(makeLabel(QStringLiteral("Приложение для работы с базой данных"),
                                QStringLiteral("DialogSubtitle")));
    top->addLayout(titles, 1);
    layout->addLayout(top);
    layout->addSpacing(6);

    auto *text = makeLabel(
        QStringLiteral(
            "<p><b>Лабораторная работа №7–8.</b> Создание приложения для базы данных.</p>"
            "<p>Студент: Ананьева Т.М.<br>"
            "Дисциплина: «Базы данных», БГУИР.</p>"
            "<p>Технологии: C++20, Qt 6 Widgets, Qt SQL (QPSQL), PostgreSQL 16.<br>"
            "Бизнес-логика: выдача и возврат дисков, лимиты тарифов и пеня.<br>"
            "Экспорт: собственный генератор OOXML (.xlsx).</p>"),
        QStringLiteral("FeatureText"));
    text->setWordWrap(true);
    layout->addWidget(text);

    auto *path = makeLabel(QStringLiteral("Подключение: %1")
                               .arg(databaseDescription()),
                           QStringLiteral("Muted"));
    path->setWordWrap(true);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(path);

    auto *buttons = new QDialogButtonBox;
    auto *close = buttons->addButton(QStringLiteral("Закрыть"),
                                     QDialogButtonBox::AcceptRole);
    close->setObjectName(QStringLiteral("PrimaryButton"));
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    layout->addWidget(buttons);

    dialog.exec();
}

void MainWindow::showStatusMessage(const QString &message, bool error)
{
    if (error) {
        QMessageBox::warning(this, QStringLiteral("Ошибка"), message);
        return;
    }
    QToolTip::showText(QCursor::pos(), message, this, QRect(), 2600);
}

void MainWindow::captureTour(const QString &directory)
{
    QDir().mkpath(directory);
    const int shotWidth = qEnvironmentVariableIntValue("VIDEO_RENTAL_SHOT_WIDTH");
    const int shotHeight = qEnvironmentVariableIntValue("VIDEO_RENTAL_SHOT_HEIGHT");
    resize(shotWidth > 0 ? shotWidth : 1440, shotHeight > 0 ? shotHeight : 960);
    show();
    settleUi();

    auto capture = [&](const QString &name) {
        settleUi();
        const QString path = QDir(directory).filePath(name);
        grab().save(path, "PNG");
    };

    selectNav(QStringLiteral("welcome"), QString());
    capture(QStringLiteral("01_dashboard.png"));

    selectNav(QStringLiteral("rental"), QStringLiteral("rentals"));
    capture(QStringLiteral("01b_rental_page.png"));

    if (m_rentalPage) {
        const QList<QComboBox *> combos = m_rentalPage->findChildren<QComboBox *>();
        for (QComboBox *combo : combos) {
            for (int index = 0; index < combo->count(); ++index) {
                if (combo->itemText(index).contains(QStringLiteral("Смирнов"))) {
                    combo->setCurrentIndex(index);
                    break;
                }
            }
        }
        capture(QStringLiteral("01c_rental_denied.png"));
    }

    selectNav(QStringLiteral("table"), QStringLiteral("film"));
    capture(QStringLiteral("02_table_films.png"));

    selectNav(QStringLiteral("table"), QStringLiteral("disk"));
    capture(QStringLiteral("03_table_disks.png"));

    selectNav(QStringLiteral("table"), QStringLiteral("client"));
    capture(QStringLiteral("03_table_clients.png"));

    selectNav(QStringLiteral("query"), QStringLiteral("L5-6"));
    capture(QStringLiteral("04_query_l5_joins.png"));

    selectNav(QStringLiteral("query"), QStringLiteral("L5-4"));
    capture(QStringLiteral("05_query_l5_left_join.png"));

    selectNav(QStringLiteral("query"), QStringLiteral("L6-4"));
    capture(QStringLiteral("06_query_l6_group.png"));

    selectNav(QStringLiteral("query"), QStringLiteral("L6-2"));
    capture(QStringLiteral("07_query_l6_scalar.png"));

    selectNav(QStringLiteral("query"), QStringLiteral("L6-6"));
    capture(QStringLiteral("08_query_l6_setops.png"));

    {
        QStringList existing;
        for (const ColumnInfo &info : m_db->columns(QStringLiteral("film")))
            existing.append(info.name);
        AddColumnDialog dialog(QStringLiteral("film"), existing, this);
        dialog.setModal(false);
        dialog.show();
        settleUi();
        dialog.grab().save(QDir(directory).filePath(QStringLiteral("09_dialog_add_column.png")),
                           "PNG");
        dialog.close();
    }

    {
        DeleteColumnDialog dialog(QStringLiteral("film"), m_db->columns(QStringLiteral("film")),
                                  this);
        dialog.setModal(false);
        dialog.show();
        settleUi();
        dialog.grab().save(QDir(directory).filePath(QStringLiteral("10_dialog_delete_column.png")),
                           "PNG");
        dialog.close();
    }

    QString error;
    selectNav(QStringLiteral("table"), QStringLiteral("disk"));
    settleUi();
    if (!exportCurrentView(QDir(directory).filePath(QStringLiteral("table_disk.xlsx")),
                           &error)) {
        qWarning("Export table demo failed: %s", qPrintable(error));
    }

    selectNav(QStringLiteral("query"), QStringLiteral("L6-4"));
    settleUi();
    if (!exportCurrentView(QDir(directory).filePath(QStringLiteral("query_publishers.xlsx")),
                           &error)) {
        qWarning("Export query demo failed: %s", qPrintable(error));
    }

    selectNav(QStringLiteral("welcome"), QString());
    settleUi();
}
