#include "updater.h"

#include "dialogs.h"
#include "version.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProgressDialog>
#include <QPushButton>
#include <QTimer>

#include <algorithm>
#include <memory>
#include <utility>

namespace pingala {

namespace {

// The first check waits this long, not to slow the start; then it is made
// again this often while the program runs.
const int FIRST_CHECK_MS = 5000;
const int CHECK_EVERY_MS = 24 * 60 * 60 * 1000;
// A server that says nothing for this long is unreachable.
const int TRANSFER_TIMEOUT_MS = 30000;
// The download is written beside the AppImage, under this ending until it is
// checked.
const char PART_SUFFIX[] = ".part";
const int BYTES_PER_KIB = 1024;

// The AppImage running; empty for a program not run as one.
QString runningAppImage()
{
    return qEnvironmentVariable("APPIMAGE");
}

QNetworkRequest request(const QUrl &url)
{
    QNetworkRequest result(url);
    result.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                        QNetworkRequest::NoLessSafeRedirectPolicy);
    result.setTransferTimeout(TRANSFER_TIMEOUT_MS);
    return result;
}

} // namespace

Updater::Updater(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
    , m_timer(new QTimer(this))
{
    connect(m_timer, &QTimer::timeout, this, [this] { check(false); });
}

void Updater::startChecking()
{
    if (!replacesItself())
        return;
    QTimer::singleShot(FIRST_CHECK_MS, this, [this] { check(false); });
    m_timer->start(CHECK_EVERY_MS);
}

void Updater::checkNow(QWidget *window)
{
    m_window = window;
    check(true);
}

QString Updater::checkNowTitle()
{
    return tr("Check for updates");
}

bool Updater::replacesItself()
{
    return !runningAppImage().isEmpty();
}

void Updater::check(bool manual)
{
    m_manual = m_manual || manual;
    // A second check while one is on would end in two offers of one build: the
    // user gets the answer of the first. A download tells of itself.
    if (m_busy)
        return;
    m_busy = true;
    const QUrl manifestUrl = updateManifestUrl();
    QNetworkReply *reply = m_network->get(request(manifestUrl));
    connect(reply, &QNetworkReply::finished, this, [this, reply, manifestUrl] {
        reply->deleteLater();
        // An HTTP status, any, means the server was reached.
        const UpdateAnswer answer = updateAnswer(
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).isValid(),
            reply->error() == QNetworkReply::NoError, reply->readAll(), manifestUrl);
        m_busy = false;
        answerCheck(answer, std::exchange(m_manual, false));
    });
}

void Updater::answerCheck(const UpdateAnswer &answer, bool manual)
{
    if (answer.status == UpdateAnswer::Status::Unreachable) {
        if (manual)
            message(tr("Update server unreachable"), true);
        return;
    }
    if (answer.status == UpdateAnswer::Status::NoManifest) {
        if (manual)
            message(tr("No update information in the newest release"), false);
        return;
    }
    const UpdateInfo &info = *answer.info;
    const QString current = QLatin1String(appVersion());
    const bool newer = compareVersions(info.version, current) > 0;
    setAvailable(newer ? info.version : QString());
    if (!manual)
        return;
    if (newer)
        offer(info);
    else
        message(tr("You are on the latest version") + QStringLiteral(" (") + current
                    + QLatin1Char(')'),
                false);
}

void Updater::setAvailable(const QString &version)
{
    if (version == m_available)
        return;
    m_available = version;
    emit availableChanged();
}

void Updater::offer(const UpdateInfo &info)
{
    QMessageBox box(QMessageBox::Information, tr("Update available"),
                    tr("Version") + QStringLiteral(": ") + info.version + QStringLiteral("\n")
                        + tr("Installed") + QStringLiteral(": ")
                        + QLatin1String(appVersion()),
                    QMessageBox::NoButton, m_window);
    box.setFont(m_font);
    QPushButton *update = box.addButton(tr("Update"), QMessageBox::AcceptRole);
    box.addButton(tr("Later"), QMessageBox::RejectRole);
    box.setDefaultButton(update);
    execDialog(box);
    if (box.clickedButton() != update)
        return;
    // Nothing here to replace: the build is on its release's page.
    if (!replacesItself())
        QDesktopServices::openUrl(latestReleaseUrl());
    else
        download(info);
}

QString Updater::newAppImagePath(const UpdateInfo &info)
{
    return QFileInfo(runningAppImage()).dir().filePath(QFileInfo(info.url.path()).fileName());
}

void Updater::download(const UpdateInfo &info)
{
    // Downloaded already: nothing to fetch, only the restart to offer.
    const QString target = newAppImagePath(info);
    if (isUpdateFile(target, info)) {
        // One fetched by a browser cannot be run as it is.
        QFile::setPermissions(target, QFile::permissions(target) | QFileDevice::ExeOwner);
        askRestart(target, info);
        return;
    }
    const QString partPath = target + QLatin1String(PART_SUFFIX);
    auto part = std::make_shared<QFile>(partPath);
    if (!part->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        message(cannotWriteText(part->errorString()), true);
        return;
    }
    m_busy = true;
    // Why writing the download failed; empty while it has not.
    auto writeError = std::make_shared<QString>();
    auto *progress = new QProgressDialog(tr("Downloading") + QStringLiteral("…"), tr("Cancel"),
                                         0, int(std::max<qint64>(info.size / BYTES_PER_KIB, 0)),
                                         m_window);
    progress->setFont(m_font);
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setValue(0);
    QNetworkReply *reply = m_network->get(request(info.url));
    // A write that fails stops the download: what is on disk is no longer
    // what came.
    connect(reply, &QNetworkReply::readyRead, this, [reply, part, writeError] {
        const QByteArray data = reply->readAll();
        if (writeError->isEmpty() && part->write(data) != data.size()) {
            *writeError = part->errorString();
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::downloadProgress, progress,
            [progress](qint64 received, qint64 total) {
                if (total > 0)
                    progress->setMaximum(int(total / BYTES_PER_KIB));
                progress->setValue(int(received / BYTES_PER_KIB));
            });
    connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    connect(progress, &QObject::destroyed, reply, &QNetworkReply::abort);
    const QPointer<QProgressDialog> shown(progress);
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, part, writeError, shown, info] {
        reply->deleteLater();
        if (shown) {
            shown->hide();
            shown->deleteLater();
        }
        const QByteArray rest = reply->readAll();
        if (writeError->isEmpty() && part->write(rest) != rest.size())
            *writeError = part->errorString();
        // The buffer goes to disk here: a write refused now is caught too.
        if (writeError->isEmpty() && !part->flush())
            *writeError = part->errorString();
        part->close();
        // A download the user stopped goes without a word.
        QString failure;
        bool stopped = false;
        if (!writeError->isEmpty())
            failure = cannotWriteText(*writeError);
        else if (reply->error() == QNetworkReply::OperationCanceledError)
            stopped = true;
        else if (reply->error() != QNetworkReply::NoError)
            failure = tr("Download failed") + QStringLiteral(": ") + reply->errorString();
        // Read back from the disk: the file put in place is the one checked.
        else if (!isUpdateFile(part->fileName(), info))
            failure = tr("Download was corrupted");
        m_busy = false;
        m_manual = false; // asked for during the download
        if (failure.isEmpty() && !stopped) {
            install(part->fileName(), info);
            return;
        }
        part->remove();
        if (!failure.isEmpty())
            message(failure, true);
    });
}

void Updater::install(const QString &part, const UpdateInfo &info)
{
    // Under its own name beside the one running, which stays as it is. A file
    // of that name already there gives way; the one running goes on from the
    // file it has open.
    const QString target = newAppImagePath(info);
    QFile::setPermissions(part, QFile::permissions(runningAppImage()) | QFileDevice::ExeOwner);
    QString reason;
    if (!putInPlace(part, target, reason)) {
        QFile::remove(part);
        message(cannotWriteText(reason), true);
        return;
    }
    askRestart(target, info);
}

void Updater::askRestart(const QString &program, const UpdateInfo &info)
{
    QMessageBox box(QMessageBox::Question, tr("Update available"),
                    tr("Version %1 is installed").arg(info.version) + QStringLiteral(". ")
                        + tr("Restart now") + QLatin1Char('?'),
                    QMessageBox::NoButton, m_window);
    box.setFont(m_font);
    QPushButton *restart = box.addButton(tr("Restart"), QMessageBox::AcceptRole);
    box.addButton(tr("Later"), QMessageBox::RejectRole);
    box.setDefaultButton(restart);
    execDialog(box);
    if (box.clickedButton() == restart)
        emit restartAsked(program);
}

QString Updater::cannotStartText(const QString &program)
{
    return tr("Cannot start %1").arg(program);
}

QString Updater::cannotWriteText(const QString &reason)
{
    const QString text = tr("Cannot write next to %1").arg(runningAppImage());
    return reason.isEmpty() ? text : text + QStringLiteral(": ") + reason;
}

void Updater::message(const QString &text, bool error)
{
    QMessageBox box(error ? QMessageBox::Warning : QMessageBox::Information, checkNowTitle(),
                    text, QMessageBox::Ok, m_window);
    box.setFont(m_font);
    execDialog(box);
}

} // namespace pingala
