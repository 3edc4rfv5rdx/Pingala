#pragma once

#include <QPushButton>

namespace pingala {

// A speaker in a ring; struck through from edge to edge while alarms are not
// heard.
class SoundButton : public QPushButton
{
    Q_OBJECT

public:
    explicit SoundButton(QWidget *parent = nullptr);

    bool isMuted() const { return m_muted; }
    void setMuted(bool muted);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    bool m_muted = false;
};

} // namespace pingala
