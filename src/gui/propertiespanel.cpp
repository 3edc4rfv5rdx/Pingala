#include "propertiespanel.h"

#include "mapedit.h"
#include "mapeditor.h"

#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace netmon {

namespace {

const int PANEL_WIDTH = 320;

// The only element of the set, or 'none' when there is none.
int onlyOf(const QSet<int> &set, int none)
{
    return set.isEmpty() ? none : *set.constBegin();
}

} // namespace

PropertiesPanel::PropertiesPanel(MapEditor *editor, QWidget *parent)
    : QWidget(parent)
    , m_editor(editor)
    , m_pages(new QStackedWidget)
    , m_emptyPage(new QWidget)
{
    setFixedWidth(PANEL_WIDTH);
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_pages);
    m_pages->addWidget(m_emptyPage);

    QFormLayout *nodeForm = addPage();
    m_name = addField(nodeForm, m_nameLabel);
    m_host = addField(nodeForm, m_hostLabel);
    m_kindLabel = new QLabel;
    m_kind = new QComboBox;
    for (NodeKind kind : {NodeKind::Router, NodeKind::WifiRouter, NodeKind::Switch,
                          NodeKind::AccessPoint, NodeKind::Server, NodeKind::Tv,
                          NodeKind::Internet, NodeKind::Other})
        m_kind->addItem(QString(), int(kind));
    nodeForm->addRow(m_kindLabel, m_kind);
    connect(m_kind, &QComboBox::activated, this, &PropertiesPanel::apply);
    m_note = addField(nodeForm, m_noteLabel);
    m_root = new QCheckBox;
    nodeForm->addRow(m_root);
    connect(m_root, &QCheckBox::clicked, this, &PropertiesPanel::apply);

    m_linkText = addField(addPage(), m_linkLabel);
    m_areaTitle = addField(addPage(), m_areaLabel);

    connect(m_editor, &MapEditor::selectionChanged, this, &PropertiesPanel::showSelection);
    retranslate();
}

QFormLayout *PropertiesPanel::addPage()
{
    QWidget *page = new QWidget;
    QFormLayout *form = new QFormLayout(page);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    m_pages->addWidget(page);
    return form;
}

QLineEdit *PropertiesPanel::addField(QFormLayout *form, QLabel *&label)
{
    label = new QLabel;
    QLineEdit *field = new QLineEdit;
    form->addRow(label, field);
    connect(field, &QLineEdit::editingFinished, this, &PropertiesPanel::apply);
    return field;
}

void PropertiesPanel::apply()
{
    const NetworkMap &map = m_editor->map();
    const int index = nodeIndex(map, m_nodeId);
    if (index >= 0) {
        MapNode node = map.nodes.at(index);
        const QString name = m_name->text().trimmed();
        // A node always has a name.
        if (name.isEmpty())
            m_name->setText(node.name);
        else
            node.name = name;
        node.host = m_host->text().trimmed();
        node.kind = static_cast<NodeKind>(m_kind->currentData().toInt());
        node.note = m_note->text().trimmed();
        m_editor->changeNode(node, m_root->isChecked());
    } else if (m_linkIndex >= 0) {
        m_editor->changeLinkLabel(m_linkIndex, m_linkText->text().trimmed());
    } else if (m_areaIndex >= 0) {
        m_editor->changeAreaTitle(m_areaIndex, m_areaTitle->text().trimmed());
    }
}

void PropertiesPanel::startTyping()
{
    QLineEdit *field = m_nodeId != NO_NODE ? m_name
                       : m_linkIndex >= 0  ? m_linkText
                       : m_areaIndex >= 0  ? m_areaTitle
                                           : nullptr;
    if (!field)
        return;
    field->setFocus();
    field->selectAll();
}

void PropertiesPanel::showSelection()
{
    const NetworkMap &map = m_editor->map();
    const MapSelection &selection = m_editor->selection();
    const bool single = selection.count() == 1;
    m_nodeId = single ? onlyOf(selection.nodes, NO_NODE) : NO_NODE;
    m_linkIndex = single ? onlyOf(selection.links, -1) : -1;
    m_areaIndex = single ? onlyOf(selection.areas, -1) : -1;

    // The fields are filled before the page changes: a field that is hidden
    // while typed into is left, and calls apply().
    QWidget *page = m_emptyPage;
    const int index = nodeIndex(map, m_nodeId);
    if (index >= 0) {
        const MapNode &node = map.nodes.at(index);
        m_name->setText(node.name);
        m_host->setText(node.host);
        m_kind->setCurrentIndex(m_kind->findData(int(node.kind)));
        m_note->setText(node.note);
        // Another node is made the root instead of this one, not none.
        m_root->setChecked(map.root == node.id);
        m_root->setEnabled(map.root != node.id);
        page = m_name->parentWidget();
    } else if (m_linkIndex >= 0) {
        m_linkText->setText(map.links.at(m_linkIndex).label);
        page = m_linkText->parentWidget();
    } else if (m_areaIndex >= 0) {
        m_areaTitle->setText(map.areas.at(m_areaIndex).title);
        page = m_areaTitle->parentWidget();
    }
    m_pages->setCurrentWidget(page);
}

void PropertiesPanel::retranslate()
{
    m_nameLabel->setText(tr("Name"));
    m_hostLabel->setText(tr("Address"));
    m_kindLabel->setText(tr("Type"));
    m_noteLabel->setText(tr("Note"));
    m_root->setText(tr("This computer is here"));
    m_linkLabel->setText(tr("Link label"));
    m_areaLabel->setText(tr("Area title"));
    const auto nameKind = [this](NodeKind kind, const QString &name) {
        m_kind->setItemText(m_kind->findData(int(kind)), name);
    };
    nameKind(NodeKind::Router, tr("Router"));
    nameKind(NodeKind::WifiRouter, tr("Wi-Fi router"));
    nameKind(NodeKind::Switch, tr("Switch"));
    nameKind(NodeKind::AccessPoint, tr("Access point"));
    nameKind(NodeKind::Server, tr("Server"));
    nameKind(NodeKind::Tv, tr("TV"));
    nameKind(NodeKind::Internet, tr("Internet"));
    nameKind(NodeKind::Other, tr("Other"));
}

void PropertiesPanel::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::LanguageChange)
        retranslate();
}

} // namespace netmon
