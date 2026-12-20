#pragma once

#include "formdialog.h"
#include "statetracker.h"

class QCheckBox;
class QComboBox;

namespace netmon {

class MapEditor;

// The properties of the one part of the map that is selected in the editor, or
// of the map itself when nothing is. OK changes them all in one step.
class PropertiesDialog : public FormDialog
{
    Q_OBJECT

public:
    // 'common' are the limits of the settings, shown where the map and the
    // node have none of their own.
    PropertiesDialog(MapEditor *editor, const MonitorConfig &common, QWidget *parent = nullptr);

    void accept() override;

private:
    void addNodeFields(const MapNode &node, bool isRoot, const MonitorConfig &common);

    // False when the dialog is to stay open.
    bool applyNode();

    MapEditor *m_editor;

    // What the fields belong to; none of these is set for the map itself.
    int m_nodeId = NO_NODE;
    int m_linkIndex = -1;
    int m_areaIndex = -1;

    // Of a link or an area.
    QLineEdit *m_text = nullptr;
    // Of a node or of the map.
    QLineEdit *m_interval = nullptr;
    // Of a node.
    QLineEdit *m_name = nullptr;
    QLineEdit *m_host = nullptr;
    QComboBox *m_kind = nullptr;
    QLineEdit *m_note = nullptr;
    QCheckBox *m_root = nullptr;
    QLineEdit *m_downAfter = nullptr;
    QLineEdit *m_loss = nullptr;
    QLineEdit *m_slow = nullptr;
};

} // namespace netmon
