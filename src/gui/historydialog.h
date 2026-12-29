#pragma once

#include "appsettings.h"
#include "history.h"

#include <QDialog>

#include <optional>

class QComboBox;
class QDateEdit;
class QLabel;
class QSplitter;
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

    // Puts back the window as it was left, what of it is kept. To be called
    // before it is shown.
    void restoreLayout(const HistoryLayout &layout);
    // As it is now; the columns of an empty table stay as they were kept.
    HistoryLayout layout() const;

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
    // Fits the columns, unless they were put back as the user left them.
    void fit(QTableWidget *table);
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
    QSplitter *m_tables = nullptr;
    // What restoreLayout() was given.
    HistoryLayout m_kept;
};

} // namespace pingala
