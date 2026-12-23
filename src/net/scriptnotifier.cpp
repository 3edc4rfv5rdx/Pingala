#include "scriptnotifier.h"

#include "jsonio.h"

#include <QDateTime>

namespace pingala {

namespace {

// A script that runs longer has hung.
const int SCRIPT_TIMEOUT_MS = 60000;
// The same script may send the messages of other programs too.
const char HEADING[] = "Pingala";
const char TEST_TIME_FORMAT[] = "yyyy-MM-dd HH:mm:ss";

void muteStreams(QProcess &process)
{
    process.setStandardInputFile(QProcess::nullDevice());
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
}

} // namespace

ScriptNotifier::ScriptNotifier(int gatherMs, QObject *parent)
    : QObject(parent)
    , m_process(new QProcess)
{
    m_gatherTimer.setSingleShot(true);
    m_gatherTimer.setInterval(gatherMs);
    connect(&m_gatherTimer, &QTimer::timeout, this, &ScriptNotifier::send);
    m_killTimer.setSingleShot(true);
    m_killTimer.setInterval(SCRIPT_TIMEOUT_MS);
    connect(&m_killTimer, &QTimer::timeout, m_process, &QProcess::kill);

    muteStreams(*m_process);
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // Any other one ends with finished().
        if (error != QProcess::FailedToStart)
            return;
        m_killTimer.stop();
        setError(withPlace(m_process->program(), tr("cannot be run")));
        emit finished();
    });
    connect(m_process, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) {
                m_killTimer.stop();
                const bool sent = status == QProcess::NormalExit && exitCode == 0;
                setError(sent ? QString()
                              : withPlace(m_process->program(), tr("the message was not sent")));
                emit finished();
            });
}

ScriptNotifier::~ScriptNotifier()
{
    // Its end is nobody's business any more.
    m_process->disconnect();
    // One still sending may finish: deleted, the process would be killed. It is
    // left to the system, as the program is ending.
    if (m_process->state() == QProcess::NotRunning)
        delete m_process;
    else
        connect(m_process, &QProcess::finished, m_process, &QObject::deleteLater);
    // The lines gathered would never be sent; nor is this one waited for.
    if (m_script.isEmpty() || m_lines.isEmpty())
        return;
    QProcess last;
    muteStreams(last);
    last.setProgram(m_script);
    last.setArguments({takeMessage()});
    last.startDetached();
}

QString ScriptNotifier::takeMessage()
{
    m_lines.prepend(QLatin1String(HEADING));
    const QString message = m_lines.join(QLatin1Char('\n'));
    m_lines.clear();
    return message;
}

void ScriptNotifier::setScript(const QString &path)
{
    if (path == m_script)
        return;
    m_script = path;
    setError(QString());
}

void ScriptNotifier::add(const QString &line)
{
    if (m_script.isEmpty())
        return;
    m_lines.append(line);
    if (!m_gatherTimer.isActive())
        m_gatherTimer.start();
}

void ScriptNotifier::send()
{
    if (m_script.isEmpty()) {
        m_lines.clear();
        return;
    }
    if (m_process->state() != QProcess::NotRunning) {
        m_gatherTimer.start(); // still busy with the message before
        return;
    }
    run(takeMessage());
}

void ScriptNotifier::sendTest()
{
    if (m_script.isEmpty() || m_process->state() != QProcess::NotRunning)
        return;
    const QString time = QDateTime::currentDateTime().toString(QLatin1String(TEST_TIME_FORMAT));
    run(QStringLiteral("%1: test %2").arg(QLatin1String(HEADING), time));
}

void ScriptNotifier::run(const QString &message)
{
    // Run as it is, with no shell: names out of the map cannot be commands.
    m_killTimer.start();
    m_process->start(m_script, {message});
}

void ScriptNotifier::setError(const QString &error)
{
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

} // namespace pingala
