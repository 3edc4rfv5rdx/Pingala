#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace pingala {

// Sends messages by running a script of the user with the text as its only
// argument. Lines that come close together go as one message. Those of a
// message that was not sent go again, later each time, or with the next lines.
class ScriptNotifier : public QObject
{
    Q_OBJECT

public:
    static constexpr int GATHER_MS = 10000;
    // Before a message is sent again: at first, and at the most.
    static constexpr int RETRY_MS = 60000;
    static constexpr int MOST_RETRY_MS = 60 * RETRY_MS;
    // So many lines wait to be sent; the oldest go first.
    static constexpr int MOST_LINES = 100;

    explicit ScriptNotifier(int gatherMs = GATHER_MS, QObject *parent = nullptr,
                            int retryMs = RETRY_MS);
    // What is gathered is sent at once, and a script that runs may finish.
    ~ScriptNotifier() override;

    // The path of the script; empty: nothing is sent.
    void setScript(const QString &path);
    void add(const QString &line);
    // Sends "Pingala: test" with the date and time at once, for finished() to
    // tell of; nothing happens while a message is being sent.
    void sendTest();

    // Why the last message was not sent; empty when it was.
    QString error() const { return m_error; }

signals:
    void errorChanged();
    // The script has ended, or could not be run; error() tells which.
    void finished();

private:
    void send();
    void run(const QString &message);
    // The script has ended with the message sent, or not.
    void end(bool sent);
    // The lines gathered as one text; there are none then.
    QString takeMessage();
    void setError(const QString &error);

    QString m_script;
    QStringList m_lines;
    // Those of the message the script has now; none for a test.
    QStringList m_sending;
    QString m_error;
    QTimer m_gatherTimer;
    QTimer m_retryTimer;
    int m_retryMs;
    // Before the next retry.
    int m_waitMs;
    QTimer m_killTimer;
    // Deleted in the destructor, but not while it runs.
    QProcess *m_process;
};

} // namespace pingala
