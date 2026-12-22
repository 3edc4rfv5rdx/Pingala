#include "hostping.h"

#include "fakepinger.h"

#include <QSignalSpy>
#include <QtTest>

#include <memory>

using namespace pingala;

namespace {

const int INTERVAL_MS = 20;
const int TIMEOUT_MS = 10;

} // namespace

class TestHostPing : public QObject
{
    Q_OBJECT

private slots:
    void countsAnswersAndLosses()
    {
        auto owned = std::make_unique<FakePinger>();
        FakePinger *pinger = owned.get();
        HostPing ping(QStringLiteral("127.0.0.1"), TIMEOUT_MS, std::move(owned), nullptr,
                      INTERVAL_MS);
        // Each request gets the next outcome: 4 ms, 2 ms, then none.
        connect(&ping, &HostPing::ended, this, [pinger] {
            if (pinger->rttMs > 3.0)
                pinger->rttMs = 2.0;
            else
                pinger->outcome = PingOutcome::Timeout;
        });
        pinger->rttMs = 4.0;
        ping.start();
        QTRY_VERIFY(ping.totals().asked >= 4);
        QCOMPARE(pinger->asked.first(), 0x7f000001u);
        QCOMPARE(ping.totals().answered, 2);
        QCOMPARE(ping.totals().least, 2.0);
        QCOMPARE(ping.totals().average(), 3.0);
        QCOMPARE(ping.totals().greatest, 4.0);
        QVERIFY(ping.totals().lossPercent() >= 50);
    }

    void tellsAnErrorOnceAndTriesOn()
    {
        auto owned = std::make_unique<FakePinger>();
        FakePinger *pinger = owned.get();
        pinger->allowed = false;
        HostPing ping(QStringLiteral("127.0.0.1"), TIMEOUT_MS, std::move(owned), nullptr,
                      INTERVAL_MS);
        QSignalSpy failed(&ping, &HostPing::failed);
        ping.start();
        QTest::qWait(INTERVAL_MS * 5);
        QCOMPARE(failed.count(), 1);
        QVERIFY(pinger->asked.isEmpty());
        pinger->allowed = true;
        QTRY_VERIFY(ping.totals().answered > 0);
    }
};

QTEST_GUILESS_MAIN(TestHostPing)
#include "test_hostping.moc"
