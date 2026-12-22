#pragma once

#include "updatecheck.h"

#include <QFont>
#include <QObject>
#include <QPointer>

class QNetworkAccessManager;
class QTimer;
class QWidget;

namespace pingala {

// The program brought up to date from its newest GitHub release
// (updatecheck.h).
//
// Unasked, a few seconds after the start and then once a day, a check only
// tells that a newer build is there (available()): nothing comes up over the
// map, where the space key acknowledges alarms. It is made only in a program
// run as an AppImage, which has something to replace.
//
// Asked, the check says what it found and offers the build: Update downloads
// the AppImage with a progress that can be stopped, checks its SHA-256, puts
// it beside the one running under its own name, leaving that one as it is,
// and offers to restart with it; outside an AppImage it opens the release's
// page instead.
class Updater : public QObject
{
    Q_OBJECT

public:
    explicit Updater(QObject *parent = nullptr);

    // Of the boxes: those of the program are large, as it runs on a TV.
    void setDialogFont(const QFont &font) { m_font = font; }
    void startChecking();
    // The boxes come up over 'window'.
    void checkNow(QWidget *window);

    static QString checkNowTitle();
    // Run as an AppImage, the program downloads a new build in its place.
    static bool replacesItself();
    // That the new build at 'program' did not start.
    static QString cannotStartText(const QString &program);

    // The version of a newer build found by the last check; empty when none.
    QString available() const { return m_available; }

signals:
    void availableChanged();
    // The new build is in place at 'program' and the user wants it run: the
    // program is to close and start it.
    void restartAsked(const QString &program);

private:
    void check(bool manual);
    void answerCheck(const UpdateAnswer &answer, bool manual);
    void setAvailable(const QString &version);
    void offer(const UpdateInfo &info);
    // Fetches the build of 'info', unless it is beside the AppImage running
    // already.
    void download(const UpdateInfo &info);
    // Gives the file 'part', downloaded and checked, its name, and offers to
    // restart with it.
    void install(const QString &part, const UpdateInfo &info);
    void askRestart(const QString &program, const UpdateInfo &info);
    // Beside the AppImage running, under its name in the release.
    static QString newAppImagePath(const UpdateInfo &info);
    // That nothing could be written beside the AppImage running, and why
    // when 'reason' is given.
    static QString cannotWriteText(const QString &reason);
    void message(const QString &text, bool error);

    QNetworkAccessManager *m_network;
    QTimer *m_timer;
    QPointer<QWidget> m_window;
    QFont m_font;
    QString m_available;
    // One check or download at a time.
    bool m_busy = false;
    // The user waits for the answer of the check that is on.
    bool m_manual = false;
};

} // namespace pingala
