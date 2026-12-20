#pragma once

#include "networkmap.h"
#include "statetracker.h"

#include <QWidget>

class QCheckBox;
class QComboBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QStackedWidget;

namespace netmon {

class MapEditor;

// The properties of the one part of the map that is selected. What is typed
// goes to the editor when the field is left.
class PropertiesPanel : public QWidget
{
    Q_OBJECT

public:
    // 'common' are the limits shown for a node that has none of its own.
    explicit PropertiesPanel(MapEditor *editor, const MonitorConfig &common = MonitorConfig(),
                             QWidget *parent = nullptr);

    // Gives the editor what is typed but not given yet.
    void apply();
    // Puts the cursor into the first field.
    void startTyping();

protected:
    void changeEvent(QEvent *event) override;

private:
    // Adds an empty page with a form to the stack.
    QFormLayout *addPage();
    // A limit: a field that may be left empty for the common one.
    QLineEdit *addLimit(QFormLayout *form, QLabel *&label, const QString &common);
    QLineEdit *addField(QFormLayout *form, QLabel *&label);
    void showSelection();
    void showLimits(const NodeLimits &limits);
    void retranslate();

    MapEditor *m_editor;
    QStackedWidget *m_pages;
    QWidget *m_emptyPage;

    // What the fields belong to; at most one of these is set.
    int m_nodeId = NO_NODE;
    int m_linkIndex = -1;
    int m_areaIndex = -1;

    QLabel *m_nameLabel = nullptr;
    QLineEdit *m_name = nullptr;
    QLabel *m_hostLabel = nullptr;
    QLineEdit *m_host = nullptr;
    QLabel *m_kindLabel = nullptr;
    QComboBox *m_kind = nullptr;
    QLabel *m_noteLabel = nullptr;
    QLineEdit *m_note = nullptr;
    QCheckBox *m_root = nullptr;
    QLabel *m_intervalLabel = nullptr;
    QLineEdit *m_interval = nullptr;
    QLabel *m_downAfterLabel = nullptr;
    QLineEdit *m_downAfter = nullptr;
    QLabel *m_lossLabel = nullptr;
    QLineEdit *m_loss = nullptr;
    QLabel *m_slowLabel = nullptr;
    QLineEdit *m_slow = nullptr;
    QLabel *m_linkLabel = nullptr;
    QLineEdit *m_linkText = nullptr;
    QLabel *m_areaLabel = nullptr;
    QLineEdit *m_areaTitle = nullptr;
};

} // namespace netmon
