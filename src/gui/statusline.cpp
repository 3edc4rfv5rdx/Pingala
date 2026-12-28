#include "statusline.h"

#include "statetracker.h"
#include "theme.h"

#include <QEvent>
#include <QMouseEvent>
#include <QTime>

namespace pingala {

namespace {

const char CLOCK_FORMAT[] = "HH:mm:ss";
const char GAP[] = "&nbsp;&nbsp; ";

} // namespace

StatusLine::StatusLine(QWidget *parent)
    : QLabel(parent)
{
    setTextFormat(Qt::RichText);
    // What is under it can still be clicked.
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_timer.setSingleShot(true);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &StatusLine::tick);
    tick();
}

void StatusLine::setCounts(const StateCounts &counts)
{
    m_counts = counts;
    const bool problems = counts.down > 0 || counts.degraded > 0;
    setAttribute(Qt::WA_TransparentForMouseEvents, !problems);
    if (problems)
        setCursor(Qt::PointingHandCursor);
    else
        unsetCursor();
    showText();
}

void StatusLine::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton)
        emit problemsWanted();
}

void StatusLine::changeEvent(QEvent *event)
{
    QLabel::changeEvent(event);
    if (event->type() == QEvent::LanguageChange)
        showText();
}

void StatusLine::showText()
{
    QString text;
    // Nothing is said of none: a red zero would look like an alarm.
    const auto add = [&text](const QString &name, int count, NodeState state) {
        if (count > 0)
            text += QStringLiteral("<span style=\"color:%1\">%2 %3</span>")
                        .arg(stateStyle(state).color.name(), name.toHtmlEscaped())
                        .arg(count)
                    + QLatin1String(GAP);
    };
    add(tr("Up"), m_counts.up, NodeState::Up);
    add(tr("Poor"), m_counts.degraded, NodeState::Degraded);
    add(tr("Down"), m_counts.down, NodeState::Down);
    setText(text + QTime::currentTime().toString(QLatin1String(CLOCK_FORMAT)));
}

void StatusLine::tick()
{
    showText();
    m_timer.start(MS_PER_SECOND - QTime::currentTime().msec());
}

} // namespace pingala
