#include "propertiesdialog.h"

#include "mapedit.h"
#include "mapeditor.h"
#include "toggleswitch.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>

#include <algorithm>

namespace pingala {

namespace {

int usualWebPort(bool https)
{
    return https ? HTTPS_PORT : HTTP_PORT;
}

} // namespace

PropertiesDialog::PropertiesDialog(MapEditor *editor, const MonitorConfig &common,
                                   const QHash<QString, QString> &taken, QWidget *parent)
    : FormDialog(parent)
    , m_editor(editor)
    , m_taken(taken)
{
    const NetworkMap &map = m_editor->map();
    const MapSelection &selection = m_editor->selection();
    if (!selection.nodes.isEmpty()) {
        const int id = *selection.nodes.constBegin();
        const int index = nodeIndex(map, id);
        if (index < 0)
            return;
        m_nodeId = id;
        setWindowTitle(tr("Node"));
        addNodeFields(map.nodes.at(index), map.root == id, common);
    } else if (!selection.links.isEmpty()) {
        m_linkIndex = *selection.links.constBegin();
        setWindowTitle(tr("Link"));
        m_text = addField(tr("Label"), map.links.at(m_linkIndex).label);
    } else {
        m_areaIndex = *selection.areas.constBegin();
        setWindowTitle(tr("Area"));
        m_text = addField(tr("Label"), map.areas.at(m_areaIndex).title);
    }
    QLineEdit *first = m_name ? m_name : m_text;
    first->setFocus();
    first->selectAll();
}

void PropertiesDialog::addNodeFields(const MapNode &node, bool isRoot, const MonitorConfig &common)
{
    m_name = addField(tr("Name"), node.name);
    m_host = addField(tr("Address"), node.host);
    QWidget *web = new QWidget;
    QHBoxLayout *webLayout = new QHBoxLayout(web);
    webLayout->setContentsMargins(0, 0, 0, 0);
    m_webPort = makeNumber(node.webPort == USUAL_PORT ? COMMON_LIMIT : node.webPort,
                           usualWebPort(node.https));
    webLayout->addWidget(m_webPort, 1);
    webLayout->addWidget(new QLabel(QStringLiteral("HTTPS")));
    m_https = new ToggleSwitch;
    m_https->setChecked(node.https);
    m_https->setAccessibleName(QStringLiteral("HTTPS"));
    connect(m_https, &QCheckBox::toggled, this, [this](bool on) {
        m_webPort->setPlaceholderText(QString::number(usualWebPort(on)));
    });
    webLayout->addWidget(m_https);
    web->setFocusProxy(m_webPort);
    addRow(tr("Web port"), web);
    m_kind = new QComboBox;
    m_kind->addItem(tr("Router"), int(NodeKind::Router));
    m_kind->addItem(tr("Wi-Fi router"), int(NodeKind::WifiRouter));
    m_kind->addItem(tr("Switch"), int(NodeKind::Switch));
    m_kind->addItem(tr("Access point"), int(NodeKind::AccessPoint));
    m_kind->addItem(tr("Server"), int(NodeKind::Server));
    m_kind->addItem(tr("Hypervisor"), int(NodeKind::Hypervisor));
    m_kind->addItem(tr("Virtual machine"), int(NodeKind::VirtualMachine));
    m_kind->addItem(tr("Backup server"), int(NodeKind::Backup));
    m_kind->addItem(tr("NAS"), int(NodeKind::Nas));
    m_kind->addItem(tr("iLO"), int(NodeKind::Ilo));
    m_kind->addItem(tr("Interface"), int(NodeKind::Interface));
    m_kind->addItem(tr("TV"), int(NodeKind::Tv));
    m_kind->addItem(tr("Internet"), int(NodeKind::Internet));
    m_kind->addItem(tr("Computer"), int(NodeKind::Computer));
    m_kind->addItem(tr("Other"), int(NodeKind::Other));
    m_kind->addItem(tr("Return"), int(NodeKind::Uplink));
    const NetworkMap &map = m_editor->map();
    for (int i = m_kind->count() - 1; i >= 0; --i) {
        if (!canBeOfKind(map, node.id, static_cast<NodeKind>(m_kind->itemData(i).toInt())))
            m_kind->removeItem(i);
    }
    m_kind->setCurrentIndex(m_kind->findData(int(node.kind)));
    addRow(tr("Type"), m_kind);

    // A node that is no part, no pill and no way back; only an iLO or an
    // interface is a part, and no pill.
    const bool canBePart = !hasParts(map, node.id) && node.branch == NO_BRANCH;
    m_partOf = new QComboBox;
    m_partOf->addItem(QStringLiteral("—"), NO_NODE);
    for (const MapNode &other : map.nodes) {
        if (other.id != node.id && other.partOf == NO_NODE
            && other.branch == NO_BRANCH && other.kind != NodeKind::Uplink && !other.isShortcut())
            m_partOf->addItem(other.name, other.id);
    }
    m_partOf->setCurrentIndex(std::max(0, m_partOf->findData(node.partOf)));
    const auto enablePartOf = [this, canBePart] {
        const int kind = m_kind->currentData().toInt();
        m_partOf->setEnabled(canBePart
                             && (kind == int(NodeKind::Ilo) || kind == int(NodeKind::Interface)));
    };
    enablePartOf();
    connect(m_kind, &QComboBox::currentIndexChanged, this, enablePartOf);
    // The way back has no address.
    connect(m_kind, &QComboBox::currentIndexChanged, this, [this] { checkField(m_host); });
    checkField(m_host);
    addRow(tr("Part of"), m_partOf);

    m_note = addField(tr("Note"), node.note);
    m_root = addSwitch(tr("This computer"), isRoot);
    // Another node is made the root instead of this one, not none.
    m_root->setEnabled(!isRoot);

    m_interval = addNumber(tr("Interval, s"), node.limits.intervalMs, common.intervalMs,
                           MS_PER_SECOND);
    m_downAfter = addNumber(downAfterLabel(), node.limits.downAfter, common.downAfter);
    m_loss = addNumber(lossLabel(), node.limits.lossPercent, common.lossPercent);
    m_slow = addNumber(slowLabel(), node.limits.slowMs, common.slowMs);
}

void PropertiesDialog::accept()
{
    if (m_nodeId != NO_NODE) {
        if (!applyNode())
            return;
    } else if (m_linkIndex >= 0) {
        m_editor->changeLinkLabel(m_linkIndex, m_text->text().trimmed());
    } else {
        m_editor->changeAreaTitle(m_areaIndex, m_text->text().trimmed());
    }
    FormDialog::accept();
}

QString PropertiesDialog::problemOf(const QWidget *field) const
{
    if (field != m_host || m_kind->currentData().toInt() == int(NodeKind::Uplink))
        return QString();
    const QString host = m_host->text().trimmed();
    if (host.isEmpty())
        return QString();
    if (!isHost(host))
        return wrongAddress();
    const QString key = hostKey(host);
    QString other = m_taken.value(key);
    for (const MapNode &each : m_editor->map().nodes) {
        if (each.id != m_nodeId && hostKey(each.host) == key)
            other = each.name;
    }
    return other.isEmpty() ? QString() : tr("same as %1").arg(other);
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
    // The way back is the node leading here, pinged on the other map.
    const bool isUplink = node.kind == NodeKind::Uplink;
    if (isUplink)
        node.host.clear();
    node.https = m_https->isChecked();
    if (!readNumber(m_webPort, PORT_RANGE, USUAL_PORT, node.webPort))
        return false;
    dropUselessMarks(node);
    const QString problem = problemOf(m_host);
    if (!problem.isEmpty())
        return refuse(m_host, problem);
    node.partOf = m_partOf->isEnabled() ? m_partOf->currentData().toInt() : NO_NODE;
    node.note = m_note->text().trimmed();
    if (!readNumber(m_interval, INTERVAL_MS_RANGE, COMMON_LIMIT, node.limits.intervalMs,
                    MS_PER_SECOND)
        || !readNumber(m_downAfter, DOWN_AFTER_RANGE, COMMON_LIMIT, node.limits.downAfter)
        || !readNumber(m_loss, LOSS_PERCENT_RANGE, COMMON_LIMIT, node.limits.lossPercent)
        || !readNumber(m_slow, SLOW_MS_RANGE, COMMON_LIMIT, node.limits.slowMs))
        return false;
    m_editor->changeNode(node, m_root->isChecked() || isUplink);
    return true;
}

} // namespace pingala
