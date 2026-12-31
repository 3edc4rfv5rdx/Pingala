#include "systemend.h"

#include <QtGlobal>

#ifdef Q_OS_UNIX

#include <QSocketNotifier>

#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

#include <utility>

namespace {

// A handler may do little: it writes a byte here, read by the event loop.
int endPipe[2];

void onEndSignal(int)
{
    const char byte = 0;
    const ssize_t written = ::write(endPipe[1], &byte, 1);
    Q_UNUSED(written);
}

} // namespace

void watchSystemEnd(QObject *context, std::function<void()> end)
{
    if (::pipe(endPipe) != 0)
        return;
    for (int fd : endPipe)
        ::fcntl(fd, F_SETFD, FD_CLOEXEC); // not for the scripts run
    auto *notifier = new QSocketNotifier(endPipe[0], QSocketNotifier::Read, context);
    QObject::connect(notifier, &QSocketNotifier::activated, context,
                     [notifier, end = std::move(end)] {
                         notifier->setEnabled(false);
                         end();
                     });
    for (int number : {SIGTERM, SIGINT, SIGHUP}) {
        struct sigaction before;
        // One ignored by whoever started the program, as by nohup, stays so.
        if (::sigaction(number, nullptr, &before) == 0 && before.sa_handler == SIG_IGN)
            continue;
        struct sigaction action = {};
        action.sa_handler = onEndSignal;
        ::sigemptyset(&action.sa_mask);
        action.sa_flags = SA_RESTART | SA_RESETHAND;
        ::sigaction(number, &action, nullptr);
    }
}

#else

void watchSystemEnd(QObject *context, std::function<void()> end)
{
    Q_UNUSED(context);
    Q_UNUSED(end);
}

#endif
