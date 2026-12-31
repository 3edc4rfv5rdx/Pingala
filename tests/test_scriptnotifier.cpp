#include "scriptnotifier.h"

#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace pingala;

namespace {

const int QUICK_MS = 50;

// A script that adds its arguments to a file beside it.
QString writeScript(const QTemporaryDir &folder, const char *ending)
{
    const QString path = folder.filePath(QStringLiteral("send.sh"));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return QString();
    file.write("#!/bin/sh\nprintf '%s|%s\\n' \"$#\" \"$1\" >> \"$(dirname \"$0\")/sent\"\n");
    file.write(ending);
    file.close();
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return path;
}

QByteArray sentBy(const QTemporaryDir &folder)
{
    QFile file(folder.filePath(QStringLiteral("sent")));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class TestScriptNotifier : public QObject
{
    Q_OBJECT

private slots:
    void sendsLinesAsOneArgument()
    {
        QTemporaryDir folder;
        ScriptNotifier notifier(QUICK_MS);
        notifier.add(QStringLiteral("lost")); // there is no script yet
        notifier.setScript(writeScript(folder, "exit 0\n"));
        notifier.add(QStringLiteral("a \"b\" $(id); c"));
        notifier.add(QStringLiteral("second"));
        QTRY_COMPARE(sentBy(folder), QByteArray("1|Pingala\na \"b\" $(id); c\nsecond\n"));
        notifier.add(QStringLiteral("third"));
        QTRY_VERIFY(sentBy(folder).endsWith("1|Pingala\nthird\n"));
        QVERIFY(notifier.error().isEmpty());
    }

    void sendsWhatIsGatheredAtTheEnd()
    {
        QTemporaryDir folder;
        const QString script =
            writeScript(folder, "sleep 1\nprintf 'done\\n' >> \"$(dirname \"$0\")/sent\"\n");
        {
            ScriptNotifier notifier(QUICK_MS);
            notifier.setScript(script);
            notifier.add(QStringLiteral("first"));
            QTRY_COMPARE(sentBy(folder), QByteArray("1|Pingala\nfirst\n"));
            notifier.add(QStringLiteral("second")); // the script is still busy
        }
        QTRY_VERIFY(sentBy(folder).contains("1|Pingala\nsecond\n"));
        QTRY_COMPARE(sentBy(folder).count("done\n"), 2); // both have finished
    }

    void sendsTestAtOnce()
    {
        QTemporaryDir folder;
        ScriptNotifier notifier(QUICK_MS);
        QSignalSpy finished(&notifier, &ScriptNotifier::finished);
        notifier.setScript(writeScript(folder, "exit 0\n"));
        notifier.sendTest();
        QTRY_COMPARE(finished.count(), 1);
        QVERIFY(sentBy(folder).startsWith("1|Pingala: test "));
        QVERIFY(notifier.error().isEmpty());
    }

    void sendsAgainWhatWasNotSent()
    {
        QTemporaryDir folder;
        ScriptNotifier notifier(QUICK_MS, nullptr, QUICK_MS);
        notifier.setScript(writeScript(folder, "exit 3\n"));
        notifier.add(QStringLiteral("lost"));
        QTRY_VERIFY(!notifier.error().isEmpty());
        writeScript(folder, "exit 0\n");
        QTRY_VERIFY(notifier.error().isEmpty());
        QVERIFY(sentBy(folder).endsWith("1|Pingala\nlost\n"));
    }

    void tellsOfFailure()
    {
        QTemporaryDir folder;
        ScriptNotifier notifier(QUICK_MS);
        QSignalSpy changes(&notifier, &ScriptNotifier::errorChanged);
        notifier.setScript(folder.filePath(QStringLiteral("none.sh")));
        notifier.add(QStringLiteral("x"));
        QTRY_VERIFY(notifier.error().contains(QStringLiteral("none.sh")));
        QCOMPARE(changes.size(), 1);

        notifier.setScript(writeScript(folder, "exit 3\n"));
        QVERIFY(notifier.error().isEmpty());
        notifier.add(QStringLiteral("x"));
        QTRY_VERIFY(notifier.error().contains(QStringLiteral("send.sh")));
        // The next one that is sent takes it away.
        writeScript(folder, "exit 0\n");
        notifier.add(QStringLiteral("y"));
        QTRY_VERIFY(notifier.error().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestScriptNotifier)
#include "test_scriptnotifier.moc"
