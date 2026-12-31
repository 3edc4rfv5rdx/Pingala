#pragma once

#include "formdialog.h"
#include "statetracker.h"

#include <QHash>

class QCheckBox;
class QComboBox;

namespace pingala {

class MapEditor;

// The properties of the one part of the map that is selected in the editor. OK
// changes them all in one step.
class PropertiesDialog : public FormDialog
{
    Q_OBJECT

public:
    // 'common' are the limits of the settings, shown where the node has none
    // of its own. 'taken': the addresses of the nodes of other maps, as
    // hostKey() gives them, with the names of those nodes; a node of this map
    // or of those may not have the address of another.
    PropertiesDialog(MapEditor *editor, const MonitorConfig &common,
                     const QHash<QString, QString> &taken = {}, QWidget *parent = nullptr);

    void accept() override;

protected:
    // Of the address.
    QString problemOf(const QWidget *field) const override;

private:
    void addNodeFields(const MapNode &node, bool isRoot, const MonitorConfig &common);

    // False when the dialog is to stay open.
    bool applyNode();

    MapEditor *m_editor;
    QHash<QString, QString> m_taken;

    // What the fields belong to: one of these is set.
    int m_nodeId = NO_NODE;
    int m_linkIndex = -1;
    int m_areaIndex = -1;

    // Of a link or an area.
    QLineEdit *m_text = nullptr;
    // Of a node.
    QLineEdit *m_name = nullptr;
    QLineEdit *m_host = nullptr;
    QCheckBox *m_https = nullptr;
    QLineEdit *m_webPort = nullptr;
    QComboBox *m_kind = nullptr;
    // The node this one is a half of; only an iLO or an interface is one.
    QComboBox *m_partOf = nullptr;
    QLineEdit *m_note = nullptr;
    QCheckBox *m_root = nullptr;
    QLineEdit *m_interval = nullptr;
    QLineEdit *m_downAfter = nullptr;
    QLineEdit *m_loss = nullptr;
    QLineEdit *m_slow = nullptr;
};

} // namespace pingala
