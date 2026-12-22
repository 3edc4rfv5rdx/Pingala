#pragma once

#include <QDialog>

class QLabel;
class QPlainTextEdit;
class QTime;

namespace pingala {

class HostPing;

// Pings one node every second while it is open, whatever the settings and the
// hours; a line for each request, and the totals under them.
class PingDialog : public QDialog
{
    Q_OBJECT

public:
    PingDialog(const QString &name, const QString &host, int timeoutMs,
               QWidget *parent = nullptr);

    QString host() const;

private:
    void addLine(const QTime &time, const QString &text);
    void showTotals();

    HostPing *m_ping;
    QPlainTextEdit *m_lines;
    QLabel *m_totals;
};

} // namespace pingala
