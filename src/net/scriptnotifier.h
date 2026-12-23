#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>

namespace pingala {

// Sends messages by running a script of the user with the text as its only
// argument. Lines that come close together go as one message.
class ScriptNotifier : public QObject
{
    Q_OBJECT

public:
    static constexpr int GATHER_MS = 10000;

    explicit ScriptNotifier(int gatherMs = GATHER_MS, QObject *parent = nullptr);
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
    // The lines gathered as one text; there are none then.
    QString takeMessage();
    void setError(const QString &error);

    QString m_script;
    QStringList m_lines;
    QString m_error;
    QTimer m_gatherTimer;
    QTimer m_killTimer;
    // Deleted in the destructor, but not while it runs.
    QProcess *m_process;
};

} // namespace pingala
