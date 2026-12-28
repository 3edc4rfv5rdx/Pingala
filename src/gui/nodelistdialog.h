#pragma once

#include <QColor>
#include <QDialog>
#include <QList>
#include <QStringList>

class QLineEdit;
class QPushButton;
class QTableWidget;

namespace pingala {

// One node of the list.
struct NodeRow
{
    // Its number in the joined map.
    int id = 0;
    QStringList cells;
    // Of its texts; invalid for the usual one.
    QColor color;
};

// A list of nodes to choose one from, by 'action', Enter or a double click.
class NodeListDialog : public QDialog
{
    Q_OBJECT

public:
    // With 'searchable' there is a field, and only the nodes with its text in
    // one of their cells are listed.
    NodeListDialog(const QString &title, const QString &action, const QStringList &headers,
                   const QList<NodeRow> &rows, bool searchable, QWidget *parent = nullptr);

    // The number of the node chosen, after the dialog was accepted.
    int chosen() const;

protected:
    // The columns are fitted to the font the window is shown in.
    void showEvent(QShowEvent *event) override;

private:
    // Hides the rows without the text, and selects one of the rest.
    void filter(const QString &text);
    // Whether a row listed is selected.
    bool hasChoice() const;

    QTableWidget *m_table;
    QPushButton *m_go;
};

} // namespace pingala
