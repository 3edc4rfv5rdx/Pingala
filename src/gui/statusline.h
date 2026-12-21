#pragma once

#include "nodestate.h"

#include <QLabel>
#include <QTimer>

namespace pingala {

// How many nodes work and how many do not, whether alarms are silent, and a
// clock, which also shows that the program is alive.
class StatusLine : public QLabel
{
    Q_OBJECT

public:
    explicit StatusLine(QWidget *parent = nullptr);

    void setCounts(const StateCounts &counts);
    // Sound is off in the settings.
    void setMuted(bool muted);

protected:
    void changeEvent(QEvent *event) override;

private:
    void showText();
    // Shows the time of now, and again when the next second begins.
    void tick();

    StateCounts m_counts;
    bool m_muted = false;
    QTimer m_timer;
};

} // namespace pingala
