#include "historydialog.h"

#include "datatable.h"
#include "statetext.h"
#include "statetracker.h"
#include "theme.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QHash>
#include <QSet>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <iterator>

namespace pingala {

namespace {

const char DATE_FORMAT[] = "yyyy-MM-dd";
const char TIME_FORMAT[] = "yyyy-MM-dd HH:mm:ss";
// So many lines of what cannot be read are shown; the rest are counted.
const int SHOWN_ERRORS = 5;
// The widths of the columns of the events, in digits; the last one, the
// reason, takes the rest.
const QList<double> EVENT_COLUMNS{18, 9, 13.5, 14.5, 9, 8, 12};

QTableWidgetItem *stateItem(NodeState state)
{
    QTableWidgetItem *item = new QTableWidgetItem(StateText::name(state));
    item->setForeground(stateStyle(state).color);
    return item;
}

QVariant keyData(const HistoryPlace &place)
{
    return QStringList{place.map, place.node, place.host};
}

} // namespace

HistoryDialog::HistoryDialog(const QString &folder, QWidget *parent,
                             const std::optional<HistoryPlace> &node)
    : QDialog(parent)
    , m_folder(folder)
    , m_wanted(node)
    , m_from(new QDateEdit)
    , m_to(new QDateEdit)
    , m_node(new QComboBox)
    , m_summaries(newDataTable({tr("Map"), tr("Node"), tr("Address"), tr("Falls"), tr("Down for")}))
    , m_table(newDataTable({tr("Time"), tr("Map"), tr("Node"), tr("Address"), tr("Was"),
                            tr("Became"), tr("Lasted"),
                            tr("Reason")}))
    , m_errors(new QLabel)
{
    setWindowTitle(tr("History"));
    const QDate today = QDate::currentDate();
    // All that is kept.
    m_from->setDate(HistoryFiles::oldestKept(today));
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

    m_tables = new QSplitter(Qt::Vertical);
    m_tables->addWidget(m_summaries);
    m_tables->addWidget(m_table);
    m_tables->setStretchFactor(1, 2);

    QPalette errorPalette = m_errors->palette();
    errorPalette.setColor(QPalette::WindowText, stateStyle(NodeState::Down).color);
    m_errors->setPalette(errorPalette);
    m_errors->setWordWrap(true);
    m_errors->hide();

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(filter);
    layout->addWidget(m_tables, 1);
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
    if (m_wanted)
        m_node->setCurrentIndex(m_node->findData(keyData(*m_wanted)));
}

void HistoryDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    fit(m_summaries);
    fit(m_table);
}

void HistoryDialog::restoreLayout(const HistoryLayout &layout)
{
    m_kept = layout;
    restoreGeometry(layout.geometry);
    m_tables->restoreState(layout.splitter);
    m_summaries->horizontalHeader()->restoreState(layout.summaries);
    m_table->horizontalHeader()->restoreState(layout.events);
}

HistoryLayout HistoryDialog::layout() const
{
    const auto columns = [](const QTableWidget *table, const QByteArray &kept) {
        return table->rowCount() > 0 ? table->horizontalHeader()->saveState() : kept;
    };
    return {saveGeometry(), m_tables->saveState(), columns(m_summaries, m_kept.summaries),
            columns(m_table, m_kept.events)};
}

void HistoryDialog::fit(QTableWidget *table)
{
    const bool events = table == m_table;
    if (!(events ? m_kept.events : m_kept.summaries).isEmpty())
        matchHeaderFont(table);
    else
        fitColumns(table, events ? EVENT_COLUMNS : QList<double>());
}

std::optional<HistoryPlace> HistoryDialog::chosenNode() const
{
    const QStringList key = m_node->currentData().toStringList();
    if (key.size() != 3)
        return std::nullopt;
    return HistoryPlace{key.at(0), key.at(1), key.at(2)};
}

void HistoryDialog::load()
{
    QStringList errors;
    // The events around the period tell what was down when it began, and of a
    // crash in it that the next start shows.
    const QDate from = m_from->date();
    const QDate to = m_to->date();
    const QDate today = QDate::currentDate();
    m_allEvents = HistoryFiles::read(m_folder, std::min(from, HistoryFiles::oldestKept(today)),
                                     std::max(to, today), errors);
    m_events.clear();
    std::copy_if(m_allEvents.cbegin(), m_allEvents.cend(), std::back_inserter(m_events),
                 [&from, &to](const HistoryEvent &event) {
                     const QDate day = event.time.date();
                     return day >= from && day <= to;
                 });
    if (errors.size() > SHOWN_ERRORS) {
        const qsizetype more = errors.size() - SHOWN_ERRORS;
        errors = errors.mid(0, SHOWN_ERRORS);
        errors.append(tr("%1 more").arg(more));
    }
    m_errors->setText(errors.join(QLatin1Char('\n')));
    m_errors->setVisible(!errors.isEmpty());

    // The nodes of the period; the one chosen stays when it is among them.
    const QVariant chosen = m_node->currentData();
    QList<HistoryPlace> nodes;
    QSet<HistoryPlace> seen;
    QHash<QString, int> sameTitle;
    const auto titleOf = [](const HistoryPlace &place) {
        return place.map + QLatin1String(": ") + place.node;
    };
    const auto addPlace = [&](const HistoryPlace &place) {
        if (seen.contains(place))
            return;
        seen.insert(place);
        nodes.append(place);
        ++sameTitle[titleOf(place)];
    };
    for (const HistoryEvent &event : std::as_const(m_events)) {
        if (event.kind == HistoryEvent::Kind::State)
            addPlace(event.place());
    }
    // One down all through the period has no event in it.
    const QList<NodeSummary> summed = summaries();
    for (const NodeSummary &summary : summed)
        addPlace(summary.place);
    if (m_wanted)
        addPlace(*m_wanted);
    std::sort(nodes.begin(), nodes.end());
    {
        const QSignalBlocker blocker(m_node);
        m_node->clear();
        m_node->addItem(tr("All nodes"), QVariant());
        for (const HistoryPlace &place : std::as_const(nodes)) {
            QString title = titleOf(place);
            // The address tells nodes of one name apart.
            if (sameTitle.value(title) > 1 && !place.host.isEmpty())
                title += QLatin1String(" (") + place.host + QLatin1Char(')');
            m_node->addItem(title, keyData(place));
        }
        m_node->setCurrentIndex(qMax(0, m_node->findData(chosen)));
    }
    showSummaries(summed);
    showEvents();
}

QList<NodeSummary> HistoryDialog::summaries() const
{
    // A period that goes on until now is summed up until now.
    const QDateTime now = QDateTime::currentDateTime();
    const QDateTime periodEnd(m_to->date().addDays(1), QTime(0, 0));
    return summarize(m_allEvents, m_from->date().startOfDay(), std::min(now, periodEnd));
}

void HistoryDialog::showSummaries(const QList<NodeSummary> &summaries)
{
    m_summaries->setRowCount(0);
    for (const NodeSummary &summary : summaries) {
        const int row = m_summaries->rowCount();
        m_summaries->insertRow(row);
        QTableWidgetItem *map = new QTableWidgetItem(summary.place.map);
        map->setData(Qt::UserRole, keyData(summary.place));
        m_summaries->setItem(row, 0, map);
        m_summaries->setItem(row, 1, new QTableWidgetItem(summary.place.node));
        m_summaries->setItem(row, 2, new QTableWidgetItem(summary.place.host));
        m_summaries->setItem(row, 3, new QTableWidgetItem(QString::number(summary.falls)));
        m_summaries->setItem(row, 4, new QTableWidgetItem(StateText::duration(
                                         summary.downSeconds * MS_PER_SECOND)));
    }
    fit(m_summaries);
}

void HistoryDialog::showEvents()
{
    const std::optional<HistoryPlace> chosen = chosenNode();
    m_table->setRowCount(0);
    for (auto it = m_events.crbegin(); it != m_events.crend(); ++it) {
        const HistoryEvent &event = *it;
        const bool state = event.kind == HistoryEvent::Kind::State;
        // The start and the stop of the program are shown with every node.
        if (state && chosen && !(event.place() == *chosen))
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
        m_table->setItem(row, 7, new QTableWidgetItem(StateText::reason(event.reason)));
    }
    fit(m_table);
}

} // namespace pingala
