#pragma once

#include "hostping.h"

#include <QDialog>
#include <QHash>
#include <QString>

class QPlainTextEdit;
class QTableWidget;

namespace pingala {

// Pings one node and the routers on the way to it every second while it is
// open, whatever the settings and the hours: above, the steps of the way, the
// node last; below, a line for each request to the node.
class PingDialog : public QDialog
{
    Q_OBJECT

public:
    // 'names' are those of the nodes by hostKey(), to tell the routers by.
    PingDialog(const QString &name, const QString &host, int timeoutMs,
               const QHash<QString, QString> &names, QWidget *parent = nullptr);

    // Keeps the size for the next one, also when the program quits.
    ~PingDialog() override;

    QString host() const;

private:
    void addLine(const QTime &time, const QString &text);
    void showRoute();
    // The line 0 is the nearest step; 'step' 0 is not known.
    void showStep(int row, int step, const QString &address, const QString &name,
                  const HostPing::Totals &totals);

    QString m_name;
    QHash<QString, QString> m_names;
    HostPing *m_ping;
    QTableWidget *m_route;
    QPlainTextEdit *m_lines;
};

} // namespace pingala
