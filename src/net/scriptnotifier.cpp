#include "scriptnotifier.h"

#include "jsonio.h"

namespace pingala {

namespace {

// A script that runs longer has hung.
const int SCRIPT_TIMEOUT_MS = 60000;
// The same script may send the messages of other programs too.
const char HEADING[] = "Pingala";

} // namespace

ScriptNotifier::ScriptNotifier(int gatherMs, QObject *parent)
    : QObject(parent)
{
    m_gatherTimer.setSingleShot(true);
    m_gatherTimer.setInterval(gatherMs);
    connect(&m_gatherTimer, &QTimer::timeout, this, &ScriptNotifier::send);
    m_killTimer.setSingleShot(true);
    m_killTimer.setInterval(SCRIPT_TIMEOUT_MS);
    connect(&m_killTimer, &QTimer::timeout, &m_process, &QProcess::kill);

    m_process.setStandardInputFile(QProcess::nullDevice());
    m_process.setStandardOutputFile(QProcess::nullDevice());
    m_process.setStandardErrorFile(QProcess::nullDevice());
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // Any other one ends with finished().
        if (error != QProcess::FailedToStart)
            return;
        m_killTimer.stop();
        setError(withPlace(m_process.program(), tr("cannot be run")));
    });
    connect(&m_process, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) {
                m_killTimer.stop();
                const bool sent = status == QProcess::NormalExit && exitCode == 0;
                setError(sent ? QString()
                              : withPlace(m_process.program(), tr("the message was not sent")));
            });
}

ScriptNotifier::~ScriptNotifier()
{
    // Its end is nobody's business any more.
    m_process.disconnect();
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished();
    }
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
    if (m_process.state() != QProcess::NotRunning) {
        m_gatherTimer.start(); // still busy with the message before
        return;
    }
    m_lines.prepend(QLatin1String(HEADING));
    const QString message = m_lines.join(QLatin1Char('\n'));
    m_lines.clear();
    // Run as it is, with no shell: names out of the map cannot be commands.
    m_killTimer.start();
    m_process.start(m_script, {message});
}

void ScriptNotifier::setError(const QString &error)
{
    if (error == m_error)
        return;
    m_error = error;
    emit errorChanged();
}

} // namespace pingala
