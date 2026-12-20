#include "propertiesdialog.h"

#include "mapedit.h"
#include "mapeditor.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLineEdit>

namespace netmon {

PropertiesDialog::PropertiesDialog(MapEditor *editor, const MonitorConfig &common,
                                   QWidget *parent)
    : FormDialog(parent)
    , m_editor(editor)
{
    const NetworkMap &map = m_editor->map();
    const MapSelection &selection = m_editor->selection();
    if (selection.isEmpty()) {
        setWindowTitle(tr("Map"));
        m_interval =
            addNumber(tr("Interval, s"), map.intervalMs, common.intervalMs, MS_PER_SECOND);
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
    addRow(tr("Type"), m_kind);
    m_note = addField(tr("Note"), node.note);
    m_root = new QCheckBox(tr("This computer"));
    m_root->setChecked(isRoot);
    // Another node is made the root instead of this one, not none.
    m_root->setEnabled(!isRoot);
    addRow(QString(), m_root);

    m_interval = addNumber(tr("Interval, s"), node.limits.intervalMs, common.intervalMs,
                           MS_PER_SECOND);
    m_downAfter = addNumber(tr("Misses"), node.limits.downAfter, common.downAfter);
    m_loss = addNumber(tr("Loss, %"), node.limits.lossPercent, common.lossPercent);
    m_slow = addNumber(tr("Slow, ms"), node.limits.slowMs, common.slowMs);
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
        if (!readNumber(m_interval, INTERVAL_MS_RANGE, COMMON_LIMIT, interval, MS_PER_SECOND))
            return;
        m_editor->changeInterval(interval);
    }
    FormDialog::accept();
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
    if (!readNumber(m_interval, INTERVAL_MS_RANGE, COMMON_LIMIT, node.limits.intervalMs,
                    MS_PER_SECOND)
        || !readNumber(m_downAfter, DOWN_AFTER_RANGE, COMMON_LIMIT, node.limits.downAfter)
        || !readNumber(m_loss, LOSS_PERCENT_RANGE, COMMON_LIMIT, node.limits.lossPercent)
        || !readNumber(m_slow, SLOW_MS_RANGE, COMMON_LIMIT, node.limits.slowMs))
        return false;
    m_editor->changeNode(node, m_root->isChecked());
    return true;
}

} // namespace netmon
