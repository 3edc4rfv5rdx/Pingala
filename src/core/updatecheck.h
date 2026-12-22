#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <optional>

namespace pingala {

// Updates come from the newest GitHub release of the program: GitHub serves
// its assets under a path that never changes, so the program knows one
// address and never a version or a tag. The release carries the AppImage and
// latest.json, which 22-RelUpload.sh writes:
//
//   {"app": "pingala", "version": "0.2.80",
//    "url": "pingala-0.2.80-x86_64.AppImage",
//    "size": 31332856, "sha256": "<lowercase hex>"}
//
// "url" is read beside the manifest unless it is a whole http(s) address.
extern const char UPDATE_APP_KEY[];
// The manifest, and the page of the newest release.
QUrl updateManifestUrl();
QUrl latestReleaseUrl();

// A build the manifest offers.
struct UpdateInfo
{
    QString version;
    QUrl url;
    // 0 when not given.
    qint64 size = 0;
    // Lowercase hex.
    QByteArray sha256;
};

// The build 'json' offers, read at 'manifestUrl'; none for a manifest that
// is not one, or one of another program.
std::optional<UpdateInfo> parseUpdateManifest(const QByteArray &json, const QUrl &manifestUrl);

// What a check found.
struct UpdateAnswer
{
    enum class Status {
        // The server never answered.
        Unreachable,
        // It answered without a manifest of this program: the newest
        // release has none yet, or the answer is not one.
        NoManifest,
        Found,
    };
    Status status = Status::Unreachable;
    // Set when Found.
    std::optional<UpdateInfo> info;
};

// The answer to a check: 'answered' when the server gave an HTTP status,
// 'ok' when that status was a success, 'body' what it sent.
UpdateAnswer updateAnswer(bool answered, bool ok, const QByteArray &body, const QUrl &manifestUrl);

// Whether the file at 'path', as it lies on disk, is the build 'info'
// names: its SHA-256, and its size when the manifest gives one. False for a
// file that cannot be read.
bool isUpdateFile(const QString &path, const UpdateInfo &info);

// Gives the file 'part' the name 'target' in one step: a file there gives way
// to it, or on failure stays as it is, with the reason in 'error'.
bool putInPlace(const QString &part, const QString &target, QString &error);

// Negative, zero or positive as version 'a' ("0.2.80") is older than,
// the same as or newer than 'b', number by number; a missing number is 0.
int compareVersions(const QString &a, const QString &b);

} // namespace pingala
