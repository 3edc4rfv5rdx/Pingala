#include "jsonio.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>

#include <climits>
#include <cmath>

namespace netmon {

namespace {

const char KEY_TYPE[] = "type";
const char KEY_FORMAT[] = "format";

} // namespace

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
        fail(QString(), tr("this is not a NetMon file of the expected kind"));
        return;
    }
    const int format = integer(root, KEY_FORMAT, QString(), 1, INT_MAX);
    if (ok() && format > newestFormat)
        fail(QString(), tr("the file was made by a newer version of NetMon"));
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
        fail(pathOf(where, key), tr("the value is missing"));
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
             tr("a whole number from %1 to %2 is expected").arg(minimum).arg(maximum));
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
             tr("a number from %1 to %2 is expected").arg(minimum).arg(maximum));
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
        fail(pathOf(where, key), tr("text is expected"));
        return QString();
    }
    return value.toString();
}

QString JsonReader::nonEmptyString(const QJsonObject &object, const char *key,
                                   const QString &where)
{
    const QString text = string(object, key, where);
    if (ok() && text.trimmed().isEmpty())
        fail(pathOf(where, key), tr("the text must not be empty"));
    return text;
}

int JsonReader::choice(const QJsonObject &object, const char *key, const QString &where,
                       const QStringList &names)
{
    const QString text = string(object, key, where);
    const int index = int(names.indexOf(text));
    if (ok() && index < 0) {
        fail(pathOf(where, key),
             withPlace(tr("one of these is expected"), names.join(QLatin1String(", "))));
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
        fail(pathOf(where, key), tr("a list is expected"));
        return {};
    }
    const QJsonArray items = value.toArray();
    QList<QJsonObject> result;
    for (int i = 0; i < int(items.size()); ++i) {
        if (!items.at(i).isObject()) {
            fail(pathOf(pathOf(where, key), i), tr("an object is expected"));
            return {};
        }
        result.append(items.at(i).toObject());
    }
    return result;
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
        error = withPlace(path, tr("cannot open the file") + QLatin1String(" (")
                                    + file.errorString() + QLatin1Char(')'));
        return false;
    }
    const QByteArray data = file.readAll();
    // A folder or a failing disk opens, but does not read.
    if (file.error() != QFileDevice::NoError) {
        error = withPlace(path, tr("cannot read the file") + QLatin1String(" (")
                                    + file.errorString() + QLatin1Char(')'));
        return false;
    }
    return parse(data, path, root, error);
}

bool JsonFile::parse(const QByteArray &data, const QString &place, QJsonObject &root,
                     QString &error)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        const int line = int(data.left(parseError.offset).count('\n')) + 1;
        error = withPlace(place, tr("the file is damaged") + QLatin1String(", ")
                                     + tr("line %1").arg(line) + QLatin1String(" (")
                                     + parseError.errorString() + QLatin1Char(')'));
        return false;
    }
    if (!document.isObject()) {
        error = withPlace(place, tr("this is not a NetMon file"));
        return false;
    }
    root = document.object();
    return true;
}

} // namespace netmon
