#include "screenawake.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QGuiApplication>
#include <QTimer>
#include <QtGui/qguiapplication_platform.h>

// Xlib defines names such as None and Bool; it comes after all of Qt.
#if QT_CONFIG(xcb)
#include <X11/Xlib.h>
#endif

namespace pingala {

namespace {

// Well within the shortest time a screen is set to blank after.
const int RESET_MS = 30000;
const int DBUS_TIMEOUT_MS = 2000;
const char SERVICE[] = "org.freedesktop.ScreenSaver";
const char PATH[] = "/org/freedesktop/ScreenSaver";
const char APPLICATION[] = "Pingala";
const char REASON[] = "The map is watched";

// On X11 the server itself blanks the screen and turns it off, and the
// screensavers of the desktops count from the last key or movement of the
// mouse as it knows it: both are put off by telling it that there was one now.
// A desktop that keeps its own count, on Wayland too, is asked over D-Bus.
class LinuxScreenAwake : public ScreenAwake
{
public:
    LinuxScreenAwake()
    {
        m_timer.setInterval(RESET_MS);
        QObject::connect(&m_timer, &QTimer::timeout, this, [this] { resetX11(); });
    }

    ~LinuxScreenAwake() override { keep(false); }

protected:
    bool keep(bool on) override
    {
        if (!on) {
            m_timer.stop();
            release();
            return true;
        }
        const bool x11 = resetX11();
        if (x11)
            m_timer.start();
        const bool asked = inhibit();
        return x11 || asked;
    }

private:
    // False when this is no X11.
    static bool resetX11()
    {
#if QT_CONFIG(xcb)
        const auto *x11 = qGuiApp ? qGuiApp->nativeInterface<QNativeInterface::QX11Application>()
                                  : nullptr;
        Display *display = x11 ? x11->display() : nullptr;
        if (!display)
            return false;
        XResetScreenSaver(display);
        XFlush(display);
        return true;
#else
        return false;
#endif
    }

    bool inhibit()
    {
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (!bus || !bus->isServiceRegistered(QLatin1String(SERVICE)))
            return false;
        QDBusInterface saver{QLatin1String(SERVICE), QLatin1String(PATH), QLatin1String(SERVICE)};
        saver.setTimeout(DBUS_TIMEOUT_MS);
        const QDBusReply<uint> cookie = saver.call(QStringLiteral("Inhibit"),
                                                   QLatin1String(APPLICATION),
                                                   QLatin1String(REASON));
        if (!cookie.isValid())
            return false;
        m_cookie = cookie.value();
        m_inhibited = true;
        return true;
    }

    void release()
    {
        if (!m_inhibited)
            return;
        m_inhibited = false;
        QDBusInterface saver{QLatin1String(SERVICE), QLatin1String(PATH), QLatin1String(SERVICE)};
        saver.setTimeout(DBUS_TIMEOUT_MS);
        saver.call(QStringLiteral("UnInhibit"), m_cookie);
    }

    QTimer m_timer;
    uint m_cookie = 0;
    bool m_inhibited = false;
};

} // namespace

std::unique_ptr<ScreenAwake> ScreenAwake::create()
{
    return std::make_unique<LinuxScreenAwake>();
}

} // namespace pingala
