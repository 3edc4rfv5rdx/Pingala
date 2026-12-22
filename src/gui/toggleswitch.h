#pragma once

#include <QCheckBox>

namespace pingala {

// A check box drawn as a switch, with no text of its own: its name stands
// before it. On, it is filled and its knob is on the right.
class ToggleSwitch : public QCheckBox
{
    Q_OBJECT

public:
    explicit ToggleSwitch(QWidget *parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    bool hitButton(const QPoint &position) const override;
    void paintEvent(QPaintEvent *event) override;
};

} // namespace pingala
