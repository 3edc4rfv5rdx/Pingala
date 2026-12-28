#pragma once

#include "nodestate.h"

#include <QLabel>
#include <QTimer>

namespace pingala {

// How many nodes work and how many do not, and a clock, which also shows that
// the program is alive.
class StatusLine : public QLabel
{
    Q_OBJECT

public:
    explicit StatusLine(QWidget *parent = nullptr);

    void setCounts(const StateCounts &counts);

signals:
    // A click while some nodes are down or poor; with all well it goes to
    // what is under the line.
    void problemsWanted();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void showText();
    // Shows the time of now, and again when the next second begins.
    void tick();

    StateCounts m_counts;
    QTimer m_timer;
};

} // namespace pingala
