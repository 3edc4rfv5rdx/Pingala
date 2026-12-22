#include "screenschedule.h"

#include <QtTest>

using namespace pingala;

class TestScreenSchedule : public QObject
{
    Q_OBJECT

private slots:
    void knowsWorkHours_data()
    {
        QTest::addColumn<QDateTime>("now");
        QTest::addColumn<bool>("isMap");
        const auto add = [](const char *name, const QDate &date, const QTime &time, bool isMap) {
            QTest::newRow(name) << QDateTime(date, time) << isMap;
        };
        const QDate monday(2026, 12, 21);
        add("before", monday, QTime(7, 29, 59), false);
        add("begin", monday, QTime(7, 30), true);
        add("last second", monday, QTime(17, 29, 59), true);
        add("end", monday, QTime(17, 30), false);
        add("friday", monday.addDays(4), QTime(12, 0), true);
        add("saturday", monday.addDays(5), QTime(12, 0), false);
        add("sunday", monday.addDays(6), QTime(12, 0), false);
        add("new year on friday", QDate(2027, 1, 1), QTime(12, 0), false);
        add("new year's eve", QDate(2026, 12, 31), QTime(12, 0), true);
    }

    void knowsWorkHours()
    {
        QFETCH(QDateTime, now);
        QFETCH(bool, isMap);
        ScreenSchedule schedule;
        QCOMPARE(isMapTime(schedule, now), isMap);
        schedule.workDays.clear();
        QVERIFY(!isMapTime(schedule, now));
        schedule = ScreenSchedule();
        schedule.screensaver = false;
        QVERIFY(isMapTime(schedule, now));
        QCOMPARE(isWorkTime(schedule, now), isMap); // it is night all the same
        schedule = ScreenSchedule();
        schedule.alwaysWork = true;
        schedule.workDays.clear();
        QVERIFY(isWorkTime(schedule, now));
        QVERIFY(isMapTime(schedule, now));
    }
};

QTEST_APPLESS_MAIN(TestScreenSchedule)
#include "test_screenschedule.moc"
