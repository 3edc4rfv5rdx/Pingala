#pragma once

#include <QObject>
#include <QString>

#include <memory>

namespace pingala {

// Keeps the screen from blanking, and the system's screensaver away, while it
// is on; one implementation for each system.
class ScreenAwake : public QObject
{
    Q_OBJECT

public:
    static std::unique_ptr<ScreenAwake> create();

    bool isOn() const { return m_on; }
    void setOn(bool on);

    // Why the screen may blank all the same; empty when nothing is wrong.
    QString error() const { return m_error; }

signals:
    void errorChanged();

protected:
    // Does what setOn() asks; returns false when the screen may blank all the
    // same.
    virtual bool keep(bool on) = 0;

private:
    bool m_on = false;
    QString m_error;
};

} // namespace pingala
