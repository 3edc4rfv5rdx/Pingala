#pragma once

#include "history.h"

#include <QDialog>

#include <optional>

class QComboBox;
class QDateEdit;
class QLabel;
class QTableWidget;

namespace pingala {

// The history of a period: above, the nodes that went down, the longest down
// first; below, the events, the newest first, of all nodes or of one.
class HistoryDialog : public QDialog
{
    Q_OBJECT

public:
    explicit HistoryDialog(const QString &folder, QWidget *parent = nullptr);

private:
    // Reads the files of the period anew.
    void load();
    void showSummaries();
    void showEvents();
    // The node chosen; nothing for all.
    std::optional<HistoryPlace> chosenNode() const;

    QString m_folder;
    QList<HistoryEvent> m_events;
    QDateEdit *m_from;
    QDateEdit *m_to;
    QComboBox *m_node;
    QTableWidget *m_summaries;
    QTableWidget *m_table;
    QLabel *m_errors;
};

} // namespace pingala
