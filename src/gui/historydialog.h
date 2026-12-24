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
    // With 'node' it opens with the events of that one.
    explicit HistoryDialog(const QString &folder, QWidget *parent = nullptr,
                           const std::optional<HistoryPlace> &node = std::nullopt);

protected:
    // The columns are fitted to the font the window is shown in, which is set
    // after it is made.
    void showEvent(QShowEvent *event) override;

private:
    // Reads the files of the period anew.
    void load();
    // Those of the period.
    QList<NodeSummary> summaries() const;
    void showSummaries(const QList<NodeSummary> &summaries);
    void showEvents();
    // The node chosen; nothing for all.
    std::optional<HistoryPlace> chosenNode() const;

    QString m_folder;
    // The node the window was opened for: listed even with nothing of it kept.
    std::optional<HistoryPlace> m_wanted;
    // All that are kept, and those of the period.
    QList<HistoryEvent> m_allEvents;
    QList<HistoryEvent> m_events;
    QDateEdit *m_from;
    QDateEdit *m_to;
    QComboBox *m_node;
    QTableWidget *m_summaries;
    QTableWidget *m_table;
    QLabel *m_errors;
};

} // namespace pingala
