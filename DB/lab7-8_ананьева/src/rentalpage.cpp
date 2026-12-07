#include "rentalpage.h"

#include "database.h"
#include "rentalservice.h"

#include <QComboBox>
#include <QDate>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

QLabel *label(const QString &text, const QString &objectName = QString(),
              QWidget *parent = nullptr)
{
    auto *result = new QLabel(text, parent);
    if (!objectName.isEmpty())
        result->setObjectName(objectName);
    return result;
}

QPushButton *button(const QString &text, const QString &objectName,
                    QWidget *parent = nullptr)
{
    auto *result = new QPushButton(text, parent);
    result->setObjectName(objectName);
    result->setCursor(Qt::PointingHandCursor);
    return result;
}

QFrame *card(QWidget *parent = nullptr)
{
    auto *frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("Card"));
    frame->setFrameShape(QFrame::NoFrame);
    auto *shadow = new QGraphicsDropShadowEffect(frame);
    shadow->setBlurRadius(28);
    shadow->setOffset(0, 7);
    shadow->setColor(QColor(15, 23, 42, 24));
    frame->setGraphicsEffect(shadow);
    return frame;
}

QFrame *statCard(const QString &title, const QColor &accent, QLabel *&value,
                 QWidget *parent)
{
    auto *frame = card(parent);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(18, 13, 18, 14);
    layout->setSpacing(2);

    auto *line = new QFrame(frame);
    line->setFixedSize(34, 3);
    line->setStyleSheet(QStringLiteral("background: %1; border-radius: 1px;")
                            .arg(accent.name()));
    layout->addWidget(line);
    layout->addSpacing(7);
    value = label(QStringLiteral("—"), QStringLiteral("StatValue"));
    layout->addWidget(value);
    layout->addWidget(label(title, QStringLiteral("StatLabel")));
    return frame;
}

QString clientStatus(const RentalClientOption &client)
{
    if (!client.hasAccount)
        return QStringLiteral("нет учётной записи");
    if (client.accountStatus == QStringLiteral("активен"))
        return QStringLiteral("активен");
    return QStringLiteral("заблокирован");
}

} // namespace

RentalPage::RentalPage(Database *database, QWidget *parent)
    : QWidget(parent),
      m_database(database),
      m_service(new RentalService(database))
{
    setObjectName(QStringLiteral("PageBody"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("RentalScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *content = new QWidget;
    content->setObjectName(QStringLiteral("PageBody"));
    auto *outer = new QVBoxLayout(content);
    outer->setContentsMargins(0, 0, 0, 2);
    outer->setSpacing(14);
    scroll->setWidget(content);
    root->addWidget(scroll);

    auto *statsRow = new QHBoxLayout;
    statsRow->setSpacing(16);
    statsRow->addWidget(statCard(QStringLiteral("активных аренд"),
                                 QColor(QStringLiteral("#0F766E")),
                                 m_activeValue, this), 1);
    statsRow->addWidget(statCard(QStringLiteral("просрочено"),
                                 QColor(QStringLiteral("#DC2626")),
                                 m_overdueValue, this), 1);
    statsRow->addWidget(statCard(QStringLiteral("свободных дисков"),
                                 QColor(QStringLiteral("#2563EB")),
                                 m_availableValue, this), 1);
    statsRow->addWidget(statCard(QStringLiteral("выручка, BYN"),
                                 QColor(QStringLiteral("#D97706")),
                                 m_revenueValue, this), 1);
    outer->addLayout(statsRow);

    auto *mainRow = new QBoxLayout(QBoxLayout::LeftToRight);
    mainRow->setSpacing(16);
    m_mainRow = mainRow;

    auto *issueCard = card(this);
    auto *issueLayout = new QVBoxLayout(issueCard);
    issueLayout->setContentsMargins(22, 18, 22, 18);
    issueLayout->setSpacing(8);
    issueLayout->addWidget(label(QStringLiteral("Выдать диск"), QStringLiteral("CardTitle")));
    auto *issueSubtitle = label(
        QStringLiteral("Выберите клиента и свободный диск. Приложение проверит "
                       "учётную запись, лимит тарифа и доступность диска."),
        QStringLiteral("Muted"));
    issueSubtitle->setWordWrap(true);
    issueLayout->addWidget(issueSubtitle);

    auto *clientLabel = label(QStringLiteral("Клиент"), QStringLiteral("Muted"));
    issueLayout->addWidget(clientLabel);
    m_clients = new QComboBox(issueCard);
    m_clients->setMinimumWidth(390);
    issueLayout->addWidget(m_clients);

    issueLayout->addWidget(label(QStringLiteral("Диск"), QStringLiteral("Muted")));
    m_disks = new QComboBox(issueCard);
    issueLayout->addWidget(m_disks);

    m_issuePreview = label(QString(), QStringLiteral("FeatureText"));
    m_issuePreview->setWordWrap(true);
    m_issuePreview->setTextFormat(Qt::RichText);
    m_issuePreview->setMinimumHeight(74);
    issueLayout->addWidget(m_issuePreview);
    issueLayout->addStretch();

    m_issueButton = button(QStringLiteral("Выдать диск"),
                           QStringLiteral("PrimaryButton"), issueCard);
    issueLayout->addWidget(m_issueButton);

    auto *issueNote = label(
        QStringLiteral("Стоимость = цена тарифа × срок проката. Пеня при возврате — "
                       "50% дневной ставки за каждый день просрочки."),
        QStringLiteral("Muted"));
    issueNote->setWordWrap(true);
    issueLayout->addWidget(issueNote);
    mainRow->addWidget(issueCard, 1);

    auto *returnCard = card(this);
    auto *returnLayout = new QVBoxLayout(returnCard);
    returnLayout->setContentsMargins(22, 18, 22, 18);
    returnLayout->setSpacing(8);
    returnLayout->addWidget(label(QStringLiteral("Принять возврат"),
                                  QStringLiteral("CardTitle")));
    auto *returnSubtitle = label(
        QStringLiteral("Выберите активную аренду. Система рассчитает пеню за "
                       "просрочку и итоговую сумму к оплате."),
        QStringLiteral("Muted"));
    returnSubtitle->setWordWrap(true);
    returnLayout->addWidget(returnSubtitle);
    returnLayout->addSpacing(6);
    returnLayout->addWidget(label(QStringLiteral("Активная аренда"),
                                  QStringLiteral("Muted")));
    m_rentals = new QComboBox(returnCard);
    m_rentals->setMinimumWidth(390);
    returnLayout->addWidget(m_rentals);

    m_returnPreview = label(QString(), QStringLiteral("FeatureText"));
    m_returnPreview->setWordWrap(true);
    m_returnPreview->setTextFormat(Qt::RichText);
    m_returnPreview->setMinimumHeight(110);
    returnLayout->addWidget(m_returnPreview);
    returnLayout->addStretch();

    m_returnButton = button(QStringLiteral("Принять возврат"),
                            QStringLiteral("PrimaryButton"), returnCard);
    returnLayout->addWidget(m_returnButton);

    auto *returnNote = label(
        QStringLiteral("Возврат фиксируется текущей датой, диск снова становится "
                       "доступен для выдачи."),
        QStringLiteral("Muted"));
    returnNote->setWordWrap(true);
    returnLayout->addWidget(returnNote);
    mainRow->addWidget(returnCard, 1);

    outer->addLayout(mainRow);

    auto *tableCard = card(this);
    auto *tableLayout = new QVBoxLayout(tableCard);
    tableLayout->setContentsMargins(18, 14, 18, 12);
    tableLayout->setSpacing(8);
    auto *tableHeader = new QHBoxLayout;
    tableHeader->addWidget(label(QStringLiteral("Активные аренды"),
                                 QStringLiteral("CardTitle")));
    tableHeader->addStretch();
    m_activeCount = label(QStringLiteral("Активных: —"), QStringLiteral("Muted"));
    tableHeader->addWidget(m_activeCount);
    auto *refreshButton = button(QStringLiteral("Обновить"),
                                 QStringLiteral("SecondaryButton"), tableCard);
    tableHeader->addWidget(refreshButton);
    tableLayout->addLayout(tableHeader);

    m_activeTable = new QTableWidget(tableCard);
    m_activeTable->setObjectName(QStringLiteral("DataTable"));
    m_activeTable->setColumnCount(5);
    m_activeTable->setHorizontalHeaderLabels({
        QStringLiteral("Клиент"), QStringLiteral("Фильм"),
        QStringLiteral("Выдано"), QStringLiteral("Срок возврата"),
        QStringLiteral("Состояние")
    });
    m_activeTable->verticalHeader()->setVisible(false);
    m_activeTable->setShowGrid(false);
    m_activeTable->setAlternatingRowColors(true);
    m_activeTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_activeTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_activeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_activeTable->setFocusPolicy(Qt::NoFocus);
    m_activeTable->horizontalHeader()->setHighlightSections(false);
    m_activeTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_activeTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_activeTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_activeTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_activeTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_activeTable->verticalHeader()->setDefaultSectionSize(34);
    m_activeTable->setMinimumHeight(150);
    tableLayout->addWidget(m_activeTable, 1);
    outer->addWidget(tableCard, 1);

    connect(m_clients, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateIssuePreview(); });
    connect(m_disks, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateIssuePreview(); });
    connect(m_rentals, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { updateReturnPreview(); });
    connect(m_issueButton, &QPushButton::clicked, this, &RentalPage::issueRental);
    connect(m_returnButton, &QPushButton::clicked, this, &RentalPage::acceptReturn);
    connect(refreshButton, &QPushButton::clicked, this, &RentalPage::refresh);

    refresh();
}

RentalPage::~RentalPage()
{
    delete m_service;
}

void RentalPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (!m_mainRow)
        return;
    const auto direction = width() < 980 ? QBoxLayout::TopToBottom
                                         : QBoxLayout::LeftToRight;
    if (m_mainRow->direction() != direction)
        m_mainRow->setDirection(direction);
}

void RentalPage::refresh()
{
    refreshClients();
    refreshDisks();
    refreshRentals();
    updateIssuePreview();
    updateReturnPreview();
    refreshStats();
    refreshActiveTable();
}

void RentalPage::refreshStats()
{
    const RentalStats stats = m_service->stats();
    m_activeValue->setText(QString::number(stats.active));
    m_overdueValue->setText(QString::number(stats.overdue));
    m_availableValue->setText(QString::number(stats.available));
    QLocale locale(QLocale::Russian, QLocale::Belarus);
    m_revenueValue->setText(locale.toString(stats.revenue, 'f', 2));
}

void RentalPage::refreshClients()
{
    const int previous = m_clients->currentData().toInt();
    const QSignalBlocker blocker(m_clients);
    m_clients->clear();
    QString error;
    const QVector<RentalClientOption> clients = m_service->clients(&error);
    for (const RentalClientOption &client : clients) {
        const QString text = QStringLiteral("%1 — %2, %3")
                                 .arg(client.fullName, client.tariffName,
                                      clientStatus(client));
        m_clients->addItem(text, client.clientId);
        const int index = m_clients->count() - 1;
        m_clients->setItemData(index,
            QStringLiteral("Тариф: %1\nЦена: %2/сутки\nЛимит: %3 дисков\n"
                           "Активных аренд: %4")
                .arg(client.tariffName, RentalService::money(client.pricePerDay))
                .arg(client.maxDisks)
                .arg(client.activeRentals),
            Qt::ToolTipRole);
    }
    const int restored = m_clients->findData(previous);
    if (restored >= 0)
        m_clients->setCurrentIndex(restored);
    m_issueButton->setEnabled(m_clients->count() > 0 && m_disks->count() > 0);
}

void RentalPage::refreshDisks()
{
    const int previous = m_disks->currentData().toInt();
    const QSignalBlocker blocker(m_disks);
    m_disks->clear();
    QString error;
    const QVector<RentalDiskOption> disks = m_service->availableDisks(&error);
    for (const RentalDiskOption &disk : disks) {
        const QString text = QStringLiteral("%1 — %2, %3 дн.")
                                 .arg(disk.filmTitle, disk.mediaType)
                                 .arg(disk.rentalPeriod);
        m_disks->addItem(text, disk.diskId);
        const int index = m_disks->count() - 1;
        m_disks->setItemData(index,
            QStringLiteral("Стоимость замены: %1")
                .arg(RentalService::money(disk.replacementCost)),
            Qt::ToolTipRole);
    }
    const int restored = m_disks->findData(previous);
    if (restored >= 0)
        m_disks->setCurrentIndex(restored);
    m_issueButton->setEnabled(m_clients->count() > 0 && m_disks->count() > 0);
}

void RentalPage::refreshRentals()
{
    const int previous = m_rentals->currentData().toInt();
    const QSignalBlocker blocker(m_rentals);
    m_rentals->clear();
    QString error;
    const QVector<ActiveRental> rentals = m_service->activeRentals(&error);
    for (const ActiveRental &rental : rentals) {
        QString text = QStringLiteral("%1 — %2")
                           .arg(rental.clientName, rental.filmTitle);
        if (rental.overdue)
            text += QStringLiteral(" (просрочено на %1 дн.)").arg(rental.overdueDays);
        m_rentals->addItem(text, rental.rentalId);
        m_rentals->setItemData(m_rentals->count() - 1,
            QStringLiteral("Выдан: %1\nСрок: %2\nСтоимость: %3")
                .arg(RentalService::dateText(rental.rentalDate),
                     RentalService::dateText(rental.dueDate),
                     RentalService::money(rental.rentalCost)),
            Qt::ToolTipRole);
    }
    const int restored = m_rentals->findData(previous);
    if (restored >= 0)
        m_rentals->setCurrentIndex(restored);
    m_returnButton->setEnabled(m_rentals->count() > 0);
}

void RentalPage::refreshActiveTable()
{
    QString error;
    const QVector<ActiveRental> rentals = m_service->activeRentals(&error);
    m_activeTable->setRowCount(0);
    for (const ActiveRental &rental : rentals) {
        const int row = m_activeTable->rowCount();
        m_activeTable->insertRow(row);
        m_activeTable->setItem(row, 0, new QTableWidgetItem(rental.clientName));
        m_activeTable->setItem(row, 1, new QTableWidgetItem(
            QStringLiteral("%1 (%2)").arg(rental.filmTitle, rental.mediaType)));
        m_activeTable->setItem(row, 2, new QTableWidgetItem(
            RentalService::dateText(rental.rentalDate)));
        m_activeTable->setItem(row, 3, new QTableWidgetItem(
            RentalService::dateText(rental.dueDate)));
        auto *state = new QTableWidgetItem(
            rental.overdue
                ? QStringLiteral("Просрочено на %1 дн.").arg(rental.overdueDays)
                : QStringLiteral("В срок"));
        if (rental.overdue)
            state->setForeground(QBrush(QColor(QStringLiteral("#B91C1C"))));
        else
            state->setForeground(QBrush(QColor(QStringLiteral("#0F766E"))));
        m_activeTable->setItem(row, 4, state);
    }
    m_activeCount->setText(QStringLiteral("Активных: %1").arg(rentals.size()));
}

void RentalPage::updateIssuePreview()
{
    if (m_clients->count() == 0 || m_disks->count() == 0) {
        m_issuePreview->setText(QStringLiteral(
            "<span style='color:#64748B'>Нет доступных клиентов или свободных дисков.</span>"));
        m_issueButton->setEnabled(false);
        return;
    }

    const RentalQuote quote = m_service->previewIssue(
        m_clients->currentData().toInt(), m_disks->currentData().toInt());
    if (!quote.valid) {
        m_issuePreview->setText(
            QStringLiteral("<span style='color:#B91C1C'><b>Операция недоступна.</b><br>%1</span>")
                .arg(quote.error.toHtmlEscaped()));
        m_issueButton->setEnabled(false);
        return;
    }

    m_issuePreview->setText(QStringLiteral(
        "<b>%1</b> → <b>%2</b><br>"
        "Срок возврата: <b>%3</b><br>"
        "Стоимость аренды: <b>%4</b><br>"
        "<span style='color:#64748B'>Тариф «%5»: %6/сутки; "
        "стоимость замены диска: %7.</span>")
        .arg(quote.clientName, quote.filmTitle, RentalService::dateText(quote.dueDate),
             RentalService::money(quote.rentalCost), quote.tariffName,
             RentalService::money(quote.pricePerDay),
             RentalService::money(quote.replacementCost)));
    m_issueButton->setEnabled(true);
}

void RentalPage::updateReturnPreview()
{
    if (m_rentals->count() == 0) {
        m_returnPreview->setText(QStringLiteral(
            "<span style='color:#64748B'>Активных аренд нет.</span>"));
        m_returnButton->setEnabled(false);
        return;
    }

    const RentalQuote quote = m_service->previewReturn(m_rentals->currentData().toInt());
    if (!quote.valid) {
        m_returnPreview->setText(
            QStringLiteral("<span style='color:#B91C1C'>%1</span>")
                .arg(quote.error.toHtmlEscaped()));
        m_returnButton->setEnabled(false);
        return;
    }

    QString text = QStringLiteral(
        "<b>%1</b> → <b>%2</b><br>"
        "Срок возврата: <b>%3</b><br>"
        "Стоимость аренды: %4<br>")
        .arg(quote.clientName, quote.filmTitle,
             RentalService::dateText(quote.dueDate),
             RentalService::money(quote.rentalCost));
    if (quote.overdueDays > 0) {
        text += QStringLiteral(
            "<span style='color:#B91C1C'>Просрочка: %1 дн. Пеня: %2.</span><br>")
                    .arg(quote.overdueDays)
                    .arg(RentalService::money(quote.lateFee));
    } else {
        text += QStringLiteral("<span style='color:#0F766E'>Просрочки нет.</span><br>");
    }
    text += QStringLiteral("Итого к оплате: <b>%1</b>.")
                .arg(RentalService::money(quote.total));
    m_returnPreview->setText(text);
    m_returnButton->setEnabled(true);
}

void RentalPage::issueRental()
{
    if (m_clients->count() == 0 || m_disks->count() == 0)
        return;

    QString error;
    QString message;
    if (!m_service->issue(m_clients->currentData().toInt(),
                          m_disks->currentData().toInt(), &error, &message)) {
        QMessageBox::warning(this, QStringLiteral("Не удалось выдать диск"), error);
        return;
    }

    QMessageBox::information(this, QStringLiteral("Диск выдан"), message);
    refresh();
    emit dataChanged();
}

void RentalPage::acceptReturn()
{
    if (m_rentals->count() == 0)
        return;

    QString error;
    QString message;
    if (!m_service->acceptReturn(m_rentals->currentData().toInt(), &error, &message)) {
        QMessageBox::warning(this, QStringLiteral("Не удалось принять возврат"), error);
        return;
    }

    QMessageBox::information(this, QStringLiteral("Возврат принят"), message);
    refresh();
    emit dataChanged();
}
