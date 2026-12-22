#pragma once

#include <QByteArray>
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

namespace pingala {

// "<place>: <message>", or the message alone when there is no place.
QString withPlace(const QString &place, const QString &message);

// Reads values out of parsed JSON and remembers the first thing that was
// wrong. Every getter takes the object, the key and 'where': the path of the
// object inside the file ("nodes[2]", empty for the root), used only for the
// message. After a failure getters return zero values, so the caller can read
// on and check ok() once at the end.
class JsonReader
{
    Q_DECLARE_TR_FUNCTIONS(pingala::JsonReader)

public:
    bool ok() const { return m_error.isEmpty(); }
    // Empty while ok(); otherwise "<where>: <what is wrong>".
    QString error() const { return m_error; }

    // Records a failure found by the caller. Only the first one is kept.
    void fail(const QString &where, const QString &message);

    // Checks "type" and "format" of a file's root object; 'newestFormat' is
    // the newest format this program reads.
    void header(const QJsonObject &root, const char *expectedType, int newestFormat);

    // All of these require the key to be present and of the right kind.
    int integer(const QJsonObject &object, const char *key, const QString &where,
                int minimum, int maximum);
    double number(const QJsonObject &object, const char *key, const QString &where,
                  int minimum, int maximum);
    QString string(const QJsonObject &object, const char *key, const QString &where);
    // Text that must not be blank.
    QString nonEmptyString(const QJsonObject &object, const char *key, const QString &where);
    // One of 'names'; returns its index in the list, or 0 after a failure.
    int choice(const QJsonObject &object, const char *key, const QString &where,
               const QStringList &names);
    // A list whose elements are all objects. The path of element i is
    // pathOf(pathOf(where, key), i).
    QList<QJsonObject> objectList(const QJsonObject &object, const char *key,
                                  const QString &where);

    // The same, but empty, false or 'absent', when the key is absent.
    int optionalInteger(const QJsonObject &object, const char *key, const QString &where,
                        int minimum, int maximum, int absent);
    bool optionalFlag(const QJsonObject &object, const char *key, const QString &where);
    QString optionalString(const QJsonObject &object, const char *key, const QString &where);
    QList<QJsonObject> optionalObjectList(const QJsonObject &object, const char *key,
                                          const QString &where);

    // "<where>.<key>", or just the key at the root.
    static QString pathOf(const QString &where, const char *key);
    // "<where>[<index>]" for an element of a list.
    static QString pathOf(const QString &where, int index);

private:
    // Fetches a value; records "missing" when the key is absent.
    bool find(const QJsonObject &object, const char *key, const QString &where, QJsonValue &value);

    QString m_error;
};

// Whole files. On failure they return false and put a message for the user
// into 'error'.
class JsonFile
{
    Q_DECLARE_TR_FUNCTIONS(pingala::JsonFile)

public:
    // The start of a file that JsonReader::header() accepts.
    static QJsonObject withHeader(const char *type, int format);

    static bool read(const QString &path, QJsonObject &root, QString &error);
    // Where backUp() puts the copy of the file: in the folder "bak" beside
    // it, with ".bak" added to the name.
    static QString backupPath(const QString &path);
    // Copies the file, if there is one, to backupPath(). A copy there already
    // is replaced at once or not at all.
    static bool backUp(const QString &path, QString &error);
    // Copies the file beside its backup, under a name with the time in it, which
    // is returned; empty when that failed.
    static QString keepAside(const QString &path, QString &error);
    // Replaces the file at once or not at all.
    static bool write(const QString &path, const QJsonObject &root, QString &error);
    // Like read(), for what a file named 'place' holds, already in memory.
    static bool parse(const QByteArray &data, const QString &place, QJsonObject &root,
                      QString &error);

    // The messages of a file that fails, with the reason the system gives;
    // for other files too.
    static QString cannotOpen(const QString &path, const QString &reason);
    static QString cannotRead(const QString &path, const QString &reason);
    static QString cannotWrite(const QString &path, const QString &reason);

private:
    static bool copy(const QString &path, const QString &target, QString &error);
    // Puts the data in the place of the file at once or not at all.
    static bool replace(const QString &path, const QByteArray &data, QString &error);
};

} // namespace pingala
