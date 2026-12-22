#include "jsonio.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

#include <climits>
#include <cmath>

namespace pingala {

namespace {

// "<path>: <what> (<reason>)"; with no reason nothing about one.
QString withReason(const QString &path, const QString &what, const QString &reason)
{
    return withPlace(path, reason.isEmpty() ? what
                                            : what + QLatin1String(" (") + reason
                                                  + QLatin1Char(')'));
}

const char BACKUP_FOLDER[] = "bak";
const char BACKUP_SUFFIX[] = ".bak";

const char KEY_TYPE[] = "type";
const char KEY_FORMAT[] = "format";

} // namespace

QJsonObject JsonFile::withHeader(const char *type, int format)
{
    QJsonObject root;
    root.insert(QLatin1String(KEY_TYPE), QLatin1String(type));
    root.insert(QLatin1String(KEY_FORMAT), format);
    return root;
}

QString withPlace(const QString &place, const QString &message)
{
    if (place.isEmpty())
        return message;
    return place + QLatin1String(": ") + message;
}

void JsonReader::fail(const QString &where, const QString &message)
{
    if (m_error.isEmpty())
        m_error = withPlace(where, message);
}

void JsonReader::header(const QJsonObject &root, const char *expectedType, int newestFormat)
{
    // A missing or different type is the same problem for the user: this is
    // not the kind of file that was asked for.
    if (root.value(QLatin1String(KEY_TYPE)).toString() != QLatin1String(expectedType)) {
        fail(QString(), tr("wrong file type"));
        return;
    }
    const int format = integer(root, KEY_FORMAT, QString(), 1, INT_MAX);
    if (ok() && format > newestFormat)
        fail(QString(), tr("made by a newer Pingala"));
}

QString JsonReader::pathOf(const QString &where, const char *key)
{
    if (where.isEmpty())
        return QLatin1String(key);
    return where + QLatin1Char('.') + QLatin1String(key);
}

QString JsonReader::pathOf(const QString &where, int index)
{
    return where + QLatin1Char('[') + QString::number(index) + QLatin1Char(']');
}

bool JsonReader::find(const QJsonObject &object, const char *key, const QString &where,
                      QJsonValue &value)
{
    const auto it = object.constFind(QLatin1String(key));
    if (it == object.constEnd()) {
        fail(pathOf(where, key), tr("missing"));
        return false;
    }
    value = it.value();
    return true;
}

int JsonReader::integer(const QJsonObject &object, const char *key, const QString &where,
                        int minimum, int maximum)
{
    QJsonValue value;
    if (!find(object, key, where, value))
        return 0;
    const double number = value.toDouble();
    // The range is checked on the double, before any conversion to int.
    if (!value.isDouble() || number != std::floor(number) || number < minimum || number > maximum) {
        fail(pathOf(where, key),
             tr("not a whole number from %1 to %2").arg(minimum).arg(maximum));
        return 0;
    }
    return static_cast<int>(number);
}

double JsonReader::number(const QJsonObject &object, const char *key, const QString &where,
                          int minimum, int maximum)
{
    QJsonValue value;
    if (!find(object, key, where, value))
        return 0.0;
    const double number = value.toDouble();
    if (!value.isDouble() || number < minimum || number > maximum) {
        fail(pathOf(where, key),
             tr("not a number from %1 to %2").arg(minimum).arg(maximum));
        return 0.0;
    }
    return number;
}

QString JsonReader::string(const QJsonObject &object, const char *key, const QString &where)
{
    QJsonValue value;
    if (!find(object, key, where, value))
        return QString();
    if (!value.isString()) {
        fail(pathOf(where, key), tr("not text"));
        return QString();
    }
    return value.toString();
}

QString JsonReader::nonEmptyString(const QJsonObject &object, const char *key,
                                   const QString &where)
{
    const QString text = string(object, key, where);
    if (ok() && text.trimmed().isEmpty())
        fail(pathOf(where, key), tr("empty"));
    return text;
}

int JsonReader::choice(const QJsonObject &object, const char *key, const QString &where,
                       const QStringList &names)
{
    const QString text = string(object, key, where);
    const int index = int(names.indexOf(text));
    if (ok() && index < 0) {
        fail(pathOf(where, key),
             withPlace(tr("not one of"), names.join(QLatin1String(", "))));
    }
    return index < 0 ? 0 : index;
}

QList<QJsonObject> JsonReader::objectList(const QJsonObject &object, const char *key,
                                          const QString &where)
{
    QJsonValue value;
    if (!find(object, key, where, value))
        return {};
    if (!value.isArray()) {
        fail(pathOf(where, key), tr("not a list"));
        return {};
    }
    const QJsonArray items = value.toArray();
    QList<QJsonObject> result;
    for (int i = 0; i < int(items.size()); ++i) {
        if (!items.at(i).isObject()) {
            fail(pathOf(pathOf(where, key), i), tr("not an object"));
            return {};
        }
        result.append(items.at(i).toObject());
    }
    return result;
}

int JsonReader::optionalInteger(const QJsonObject &object, const char *key, const QString &where,
                                int minimum, int maximum, int absent)
{
    return object.contains(QLatin1String(key)) ? integer(object, key, where, minimum, maximum)
                                               : absent;
}

bool JsonReader::optionalFlag(const QJsonObject &object, const char *key, const QString &where)
{
    const QJsonValue value = object.value(QLatin1String(key));
    if (!value.isUndefined() && !value.isBool())
        fail(pathOf(where, key), tr("not true or false"));
    return value.toBool();
}

QString JsonReader::optionalString(const QJsonObject &object, const char *key,
                                   const QString &where)
{
    return object.contains(QLatin1String(key)) ? string(object, key, where) : QString();
}

QList<QJsonObject> JsonReader::optionalObjectList(const QJsonObject &object, const char *key,
                                                  const QString &where)
{
    if (!object.contains(QLatin1String(key)))
        return {};
    return objectList(object, key, where);
}

bool JsonFile::read(const QString &path, QJsonObject &root, QString &error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = cannotOpen(path, file.errorString());
        return false;
    }
    const QByteArray data = file.readAll();
    // A folder or a failing disk opens, but does not read.
    if (file.error() != QFileDevice::NoError) {
        error = cannotRead(path, file.errorString());
        return false;
    }
    return parse(data, path, root, error);
}

QString JsonFile::backupPath(const QString &path)
{
    const QFileInfo file(path);
    return QDir(file.absolutePath())
        .filePath(QLatin1String(BACKUP_FOLDER) + QLatin1Char('/') + file.fileName()
                  + QLatin1String(BACKUP_SUFFIX));
}

bool JsonFile::backUp(const QString &path, QString &error)
{
    if (!QFile::exists(path))
        return true;
    return copy(path, backupPath(path), error);
}

QString JsonFile::keepAside(const QString &path, QString &error)
{
    const QString time = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString target = backupPath(path + QLatin1Char('.') + time);
    return copy(path, target, error) ? target : QString();
}

bool JsonFile::copy(const QString &path, const QString &target, QString &error)
{
    const QString folder = QFileInfo(target).absolutePath();
    if (!QDir().mkpath(folder)) {
        error = withPlace(folder, tr("cannot write"));
        return false;
    }
    QFile current(path);
    if (!current.open(QIODevice::ReadOnly)) {
        error = cannotOpen(path, current.errorString());
        return false;
    }
    const QByteArray data = current.readAll();
    if (current.error() != QFileDevice::NoError) {
        error = cannotRead(path, current.errorString());
        return false;
    }
    return replace(target, data, error);
}

bool JsonFile::write(const QString &path, const QJsonObject &root, QString &error)
{
    return replace(path, QJsonDocument(root).toJson(), error);
}

bool JsonFile::replace(const QString &path, const QByteArray &data, QString &error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = cannotWrite(path, file.errorString());
        return false;
    }
    file.write(data);
    // Also tells of a failure of the writing itself.
    if (!file.commit()) {
        error = cannotWrite(path, file.errorString());
        return false;
    }
    return true;
}

QString JsonFile::cannotOpen(const QString &path, const QString &reason)
{
    return withReason(path, tr("cannot open"), reason);
}

QString JsonFile::cannotRead(const QString &path, const QString &reason)
{
    return withReason(path, tr("cannot read"), reason);
}

QString JsonFile::cannotWrite(const QString &path, const QString &reason)
{
    return withReason(path, tr("cannot write"), reason);
}

bool JsonFile::parse(const QByteArray &data, const QString &place, QJsonObject &root,
                     QString &error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        const int line = int(data.left(parseError.offset).count('\n')) + 1;
        error = withPlace(place, tr("file damaged") + QLatin1String(", ")
                                     + tr("line %1").arg(line) + QLatin1String(" (")
                                     + parseError.errorString() + QLatin1Char(')'));
        return false;
    }
    if (!document.isObject()) {
        error = withPlace(place, tr("not a Pingala file"));
        return false;
    }
    root = document.object();
    return true;
}

} // namespace pingala
