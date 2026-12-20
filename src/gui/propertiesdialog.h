#pragma once

#include "networkmap.h"
#include "statetracker.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;

namespace netmon {

class MapEditor;

// The properties of the one part of the map that is selected in the editor.
// OK changes them all in one step; with something wrong typed it says what
// and stays open.
class PropertiesDialog : public QDialog
{
    Q_OBJECT

public:
    // 'common' are the limits shown for a node that has none of its own.
    PropertiesDialog(MapEditor *editor, const MonitorConfig &common, QWidget *parent = nullptr);

    void accept() override;

private:
    QLineEdit *addField(const QString &label, const QString &text);
    // A number that may be left out for the common one. It is typed in units
    // of which 'scale' make one of the value kept.
    QLineEdit *addLimit(const QString &label, int own, int common, double scale = 1.0);
    void addNodeFields(const MapNode &node, bool isRoot, const MonitorConfig &common);

    // These return false when the dialog is to stay open.
    bool applyNode();
    bool readLimit(QLineEdit *field, const Range &range, int &limit, double scale = 1.0);
    bool refuse(QLineEdit *field, const QString &reason);

    MapEditor *m_editor;
    QFormLayout *m_form;
    QLabel *m_hint;

    // What the fields belong to; at most one of these is set.
    int m_nodeId = NO_NODE;
    int m_linkIndex = -1;
    int m_areaIndex = -1;

    // Of a link or an area.
    QLineEdit *m_text = nullptr;
    // Of a node.
    QLineEdit *m_name = nullptr;
    QLineEdit *m_host = nullptr;
    QComboBox *m_kind = nullptr;
    QLineEdit *m_note = nullptr;
    QCheckBox *m_root = nullptr;
    QLineEdit *m_interval = nullptr;
    QLineEdit *m_downAfter = nullptr;
    QLineEdit *m_loss = nullptr;
    QLineEdit *m_slow = nullptr;
};

} // namespace netmon
