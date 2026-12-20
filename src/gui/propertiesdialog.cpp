#include "propertiesdialog.h"

#include "jsonio.h"
#include "mapedit.h"
#include "mapeditor.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>

#include <cmath>

namespace netmon {

namespace {

const int FIELD_WIDTH = 360;
// The interval is kept in milliseconds and typed in seconds.
const double MS_PER_SECOND = 1000.0;

QString numberText(int value, double scale)
{
    return QString::number(value / scale);
}

} // namespace

PropertiesDialog::PropertiesDialog(MapEditor *editor, const MonitorConfig &common,
                                   QWidget *parent)
    : QDialog(parent)
    , m_editor(editor)
    , m_form(new QFormLayout)
    , m_hint(new QLabel)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(m_form);
    QPalette hintPalette = m_hint->palette();
    hintPalette.setColor(QPalette::WindowText, stateStyle(NodeState::Down).color);
    m_hint->setPalette(hintPalette);
    m_hint->hide();
    layout->addWidget(m_hint);
    QDialogButtonBox *buttons =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &PropertiesDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &PropertiesDialog::reject);
    layout->addWidget(buttons);

    const NetworkMap &map = m_editor->map();
    const MapSelection &selection = m_editor->selection();
    if (selection.isEmpty()) {
        setWindowTitle(tr("Map"));
        m_interval = addLimit(tr("Interval, s"), map.intervalMs, common.intervalMs, MS_PER_SECOND);
    } else if (!selection.nodes.isEmpty()) {
        const int id = *selection.nodes.constBegin();
        const int index = nodeIndex(map, id);
        if (index < 0)
            return;
        m_nodeId = id;
        setWindowTitle(tr("Node"));
        addNodeFields(map.nodes.at(index), map.root == id, common.forNode(map, NodeLimits()));
    } else if (!selection.links.isEmpty()) {
        m_linkIndex = *selection.links.constBegin();
        setWindowTitle(tr("Link"));
        m_text = addField(tr("Label"), map.links.at(m_linkIndex).label);
    } else {
        m_areaIndex = *selection.areas.constBegin();
        setWindowTitle(tr("Area"));
        m_text = addField(tr("Label"), map.areas.at(m_areaIndex).title);
    }
    QLineEdit *first = m_name ? m_name : m_text ? m_text : m_interval;
    first->setFocus();
    first->selectAll();
}

QLineEdit *PropertiesDialog::addField(const QString &label, const QString &text)
{
    QLineEdit *field = new QLineEdit(text);
    field->setMinimumWidth(FIELD_WIDTH);
    m_form->addRow(label, field);
    return field;
}

QLineEdit *PropertiesDialog::addLimit(const QString &label, int own, int common, double scale)
{
    QLineEdit *field = addField(label, own == COMMON_LIMIT ? QString() : numberText(own, scale));
    field->setPlaceholderText(numberText(common, scale));
    return field;
}

void PropertiesDialog::addNodeFields(const MapNode &node, bool isRoot, const MonitorConfig &common)
{
    m_name = addField(tr("Name"), node.name);
    m_host = addField(tr("Address"), node.host);
    m_kind = new QComboBox;
    m_kind->addItem(tr("Router"), int(NodeKind::Router));
    m_kind->addItem(tr("Wi-Fi router"), int(NodeKind::WifiRouter));
    m_kind->addItem(tr("Switch"), int(NodeKind::Switch));
    m_kind->addItem(tr("Access point"), int(NodeKind::AccessPoint));
    m_kind->addItem(tr("Server"), int(NodeKind::Server));
    m_kind->addItem(tr("TV"), int(NodeKind::Tv));
    m_kind->addItem(tr("Internet"), int(NodeKind::Internet));
    m_kind->addItem(tr("Other"), int(NodeKind::Other));
    m_kind->setCurrentIndex(m_kind->findData(int(node.kind)));
    m_form->addRow(tr("Type"), m_kind);
    m_note = addField(tr("Note"), node.note);
    m_root = new QCheckBox(tr("This computer"));
    m_root->setChecked(isRoot);
    // Another node is made the root instead of this one, not none.
    m_root->setEnabled(!isRoot);
    m_form->addRow(QString(), m_root);

    m_interval = addLimit(tr("Interval, s"), node.limits.intervalMs, common.intervalMs,
                          MS_PER_SECOND);
    m_downAfter = addLimit(tr("Misses"), node.limits.downAfter, common.downAfter);
    m_loss = addLimit(tr("Loss, %"), node.limits.lossPercent, common.lossPercent);
    m_slow = addLimit(tr("Slow, ms"), node.limits.slowMs, common.slowMs);
}

void PropertiesDialog::accept()
{
    if (m_nodeId != NO_NODE) {
        if (!applyNode())
            return;
    } else if (m_linkIndex >= 0) {
        m_editor->changeLinkLabel(m_linkIndex, m_text->text().trimmed());
    } else if (m_areaIndex >= 0) {
        m_editor->changeAreaTitle(m_areaIndex, m_text->text().trimmed());
    } else {
        int interval = COMMON_LIMIT;
        if (!readLimit(m_interval, INTERVAL_MS_RANGE, interval, MS_PER_SECOND))
            return;
        m_editor->changeInterval(interval);
    }
    QDialog::accept();
}

bool PropertiesDialog::applyNode()
{
    const NetworkMap &map = m_editor->map();
    const int index = nodeIndex(map, m_nodeId);
    if (index < 0)
        return true;
    MapNode node = map.nodes.at(index);
    node.name = m_name->text().trimmed();
    if (node.name.isEmpty())
        return refuse(m_name, tr("empty"));
    node.host = m_host->text().trimmed();
    node.kind = static_cast<NodeKind>(m_kind->currentData().toInt());
    node.note = m_note->text().trimmed();
    if (!readLimit(m_interval, INTERVAL_MS_RANGE, node.limits.intervalMs, MS_PER_SECOND)
        || !readLimit(m_downAfter, DOWN_AFTER_RANGE, node.limits.downAfter)
        || !readLimit(m_loss, LOSS_PERCENT_RANGE, node.limits.lossPercent)
        || !readLimit(m_slow, SLOW_MS_RANGE, node.limits.slowMs))
        return false;
    m_editor->changeNode(node, m_root->isChecked());
    return true;
}

bool PropertiesDialog::readLimit(QLineEdit *field, const Range &range, int &limit, double scale)
{
    QString text = field->text().trimmed();
    if (text.isEmpty()) {
        limit = COMMON_LIMIT;
        return true;
    }
    text.replace(QLatin1Char(','), QLatin1Char('.'));
    bool ok = false;
    const double value = std::round(text.toDouble(&ok) * scale);
    // The range is checked before any conversion to int.
    if (!ok || !(value >= range.least && value <= range.most)) {
        return refuse(field, numberText(range.least, scale) + QStringLiteral(" - ")
                                 + numberText(range.most, scale));
    }
    limit = int(value);
    return true;
}

bool PropertiesDialog::refuse(QLineEdit *field, const QString &reason)
{
    const QLabel *label = qobject_cast<QLabel *>(m_form->labelForField(field));
    m_hint->setText(withPlace(label ? label->text() : QString(), reason));
    m_hint->show();
    field->setFocus();
    field->selectAll();
    return false;
}

} // namespace netmon
