#include "historydialog.h"

#include "statetext.h"
#include "statetracker.h"
#include "theme.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPair>
#include <QSet>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace pingala {

namespace {

const char DATE_FORMAT[] = "yyyy-MM-dd";
const char TIME_FORMAT[] = "yyyy-MM-dd HH:mm:ss";
// So many lines of what cannot be read are shown; the rest are counted.
const int SHOWN_ERRORS = 5;

QTableWidget *newTable(const QStringList &headers)
{
    QTableWidget *table = new QTableWidget(0, int(headers.size()));
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setStretchLastSection(true);
    return table;
}

QTableWidgetItem *stateItem(NodeState state)
{
    QTableWidgetItem *item = new QTableWidgetItem(StateText::name(state));
    item->setForeground(stateStyle(state).color);
    return item;
}

QVariant keyData(const QString &map, const QString &node)
{
    return QStringList{map, node};
}

} // namespace

HistoryDialog::HistoryDialog(const QString &folder, QWidget *parent)
    : QDialog(parent)
    , m_folder(folder)
    , m_from(new QDateEdit)
    , m_to(new QDateEdit)
    , m_node(new QComboBox)
    , m_summaries(newTable({tr("Map"), tr("Node"), tr("Falls"), tr("Down for")}))
    , m_table(newTable({tr("Time"), tr("Map"), tr("Node"), tr("Address"), tr("Was"),
                        tr("Became"), tr("Lasted")}))
    , m_errors(new QLabel)
{
    setWindowTitle(tr("History"));
    const QDate today = QDate::currentDate();
    // All that is kept: this month and the one before.
    m_from->setDate(QDate(today.year(), today.month(), 1).addMonths(-1));
    m_to->setDate(today);
    for (QDateEdit *edit : {m_from, m_to}) {
        edit->setDisplayFormat(QLatin1String(DATE_FORMAT));
        edit->setCalendarPopup(true);
    }
    m_node->setSizeAdjustPolicy(QComboBox::AdjustToContents);

    QHBoxLayout *filter = new QHBoxLayout;
    filter->addWidget(new QLabel(tr("From")));
    filter->addWidget(m_from);
    filter->addWidget(new QLabel(tr("To")));
    filter->addWidget(m_to);
    filter->addWidget(new QLabel(tr("Node")));
    filter->addWidget(m_node);
    filter->addStretch();

    QSplitter *tables = new QSplitter(Qt::Vertical);
    tables->addWidget(m_summaries);
    tables->addWidget(m_table);
    tables->setStretchFactor(1, 2);

    QPalette errorPalette = m_errors->palette();
    errorPalette.setColor(QPalette::WindowText, stateStyle(NodeState::Down).color);
    m_errors->setPalette(errorPalette);
    m_errors->setWordWrap(true);
    m_errors->hide();

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(filter);
    layout->addWidget(tables, 1);
    layout->addWidget(m_errors);
    layout->addWidget(buttons);

    connect(m_from, &QDateEdit::dateChanged, this, &HistoryDialog::load);
    connect(m_to, &QDateEdit::dateChanged, this, &HistoryDialog::load);
    connect(m_node, &QComboBox::currentIndexChanged, this, &HistoryDialog::showEvents);
    // A node in the upper table: its events in the lower one.
    connect(m_summaries, &QTableWidget::cellClicked, this, [this](int row) {
        const QTableWidgetItem *item = m_summaries->item(row, 0);
        if (item)
            m_node->setCurrentIndex(qMax(0, m_node->findData(item->data(Qt::UserRole))));
    });
    load();
}

QPair<QString, QString> HistoryDialog::chosenNode() const
{
    const QStringList key = m_node->currentData().toStringList();
    return key.size() == 2 ? qMakePair(key.at(0), key.at(1)) : QPair<QString, QString>();
}

void HistoryDialog::load()
{
    QStringList errors;
    m_events = HistoryFiles::read(m_folder, m_from->date(), m_to->date(), errors);
    if (errors.size() > SHOWN_ERRORS) {
        const qsizetype more = errors.size() - SHOWN_ERRORS;
        errors = errors.mid(0, SHOWN_ERRORS);
        errors.append(tr("%1 more").arg(more));
    }
    m_errors->setText(errors.join(QLatin1Char('\n')));
    m_errors->setVisible(!errors.isEmpty());

    // The nodes of the period; the one chosen stays when it is among them.
    const QVariant chosen = m_node->currentData();
    QList<QPair<QString, QString>> nodes;
    QSet<QPair<QString, QString>> seen;
    for (const HistoryEvent &event : std::as_const(m_events)) {
        const QPair<QString, QString> key(event.map, event.node);
        if (event.kind == HistoryEvent::Kind::State && !seen.contains(key)) {
            seen.insert(key);
            nodes.append(key);
        }
    }
    std::sort(nodes.begin(), nodes.end());
    {
        const QSignalBlocker blocker(m_node);
        m_node->clear();
        m_node->addItem(tr("All nodes"), QVariant());
        for (const auto &[map, node] : std::as_const(nodes))
            m_node->addItem(map + QLatin1String(": ") + node, keyData(map, node));
        m_node->setCurrentIndex(qMax(0, m_node->findData(chosen)));
    }
    showSummaries();
    showEvents();
}

void HistoryDialog::showSummaries()
{
    // A period that goes on until now is summed up until now.
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime periodEnd(m_to->date().addDays(1), QTime(0, 0));
    const QList<NodeSummary> summaries = summarize(m_events, std::min(now, periodEnd));
    m_summaries->setRowCount(0);
    for (const NodeSummary &summary : summaries) {
        const int row = m_summaries->rowCount();
        m_summaries->insertRow(row);
        QTableWidgetItem *map = new QTableWidgetItem(summary.map);
        map->setData(Qt::UserRole, keyData(summary.map, summary.node));
        m_summaries->setItem(row, 0, map);
        m_summaries->setItem(row, 1, new QTableWidgetItem(summary.node));
        m_summaries->setItem(row, 2, new QTableWidgetItem(QString::number(summary.falls)));
        m_summaries->setItem(row, 3, new QTableWidgetItem(StateText::duration(
                                         summary.downSeconds * MS_PER_SECOND)));
    }
    m_summaries->resizeColumnsToContents();
}

void HistoryDialog::showEvents()
{
    const QPair<QString, QString> chosen = chosenNode();
    const bool all = chosen.first.isEmpty() && chosen.second.isEmpty();
    m_table->setRowCount(0);
    for (auto it = m_events.crbegin(); it != m_events.crend(); ++it) {
        const HistoryEvent &event = *it;
        const bool state = event.kind == HistoryEvent::Kind::State;
        // The start and the stop of the program are shown with every node.
        if (state && !all && qMakePair(event.map, event.node) != chosen)
            continue;
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0,
                         new QTableWidgetItem(event.time.toString(QLatin1String(TIME_FORMAT))));
        if (!state) {
            m_table->setItem(row, 2,
                             new QTableWidgetItem(event.kind == HistoryEvent::Kind::Started
                                                      ? tr("Program started")
                                                      : tr("Program stopped")));
            continue;
        }
        m_table->setItem(row, 1, new QTableWidgetItem(event.map));
        m_table->setItem(row, 2, new QTableWidgetItem(event.node));
        m_table->setItem(row, 3, new QTableWidgetItem(event.host));
        m_table->setItem(row, 4, stateItem(event.from));
        m_table->setItem(row, 5, stateItem(event.to));
        if (event.lastedSeconds >= 0)
            m_table->setItem(row, 6, new QTableWidgetItem(StateText::duration(
                                         event.lastedSeconds * MS_PER_SECOND)));
    }
    m_table->resizeColumnsToContents();
}

} // namespace pingala
