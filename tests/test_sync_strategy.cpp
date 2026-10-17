#include "sync/SyncStrategy.h"

#include <QTimeZone>
#include <QtTest>

namespace {

const QDateTime kNow(QDate(2026, 10, 12), QTime(12, 0), QTimeZone::UTC);

// A flight with a given status, saved some minutes ago, departing some minutes from now
Flight makeFlight(const QString& status, int savedMinutesAgo, int departsInMinutes)
{
    Flight flight;
    flight.id = "20261012+KL+1001";
    flight.status = status;
    flight.fetchedAt = kNow.addSecs(-savedMinutesAgo * 60);

    FlightLeg leg;
    leg.departure.scheduled = kNow.addSecs(departsInMinutes * 60);
    flight.legs.append(leg);

    return flight;
}

} // namespace

class TestSyncStrategy : public QObject {
    Q_OBJECT

private slots:
    void alwaysRefreshes();
    void manualNeverRefreshes();
    void timeBasedRespectsTtl();
    void statusBasedWaitsLongerWhenArrived();
    void statusBasedRefreshesOftenWhenDepartingSoon();
    void statusBasedWaitsWhenDepartureIsFar();
    void unknownAgeAlwaysRefreshes();
};

void TestSyncStrategy::alwaysRefreshes()
{
    AlwaysRefreshStrategy strategy;
    QVERIFY(strategy.shouldRefresh(makeFlight("ON_TIME", 0, 600), kNow));
}

void TestSyncStrategy::manualNeverRefreshes()
{
    ManualRefreshStrategy strategy;
    QVERIFY(!strategy.shouldRefresh(makeFlight("ON_TIME", 600, 60), kNow));
}

void TestSyncStrategy::timeBasedRespectsTtl()
{
    TimeBasedStrategy strategy(5 * 60);
    QVERIFY(!strategy.shouldRefresh(makeFlight("ON_TIME", 4, 600), kNow));   // 4 min old: fresh
    QVERIFY(strategy.shouldRefresh(makeFlight("ON_TIME", 5, 600), kNow));    // 5 min old: refresh
}

void TestSyncStrategy::statusBasedWaitsLongerWhenArrived()
{
    StatusBasedStrategy strategy;
    QVERIFY(!strategy.shouldRefresh(makeFlight("ARRIVED", 10, -120), kNow));  // 10 min: still fresh
    QVERIFY(strategy.shouldRefresh(makeFlight("ARRIVED", 15, -120), kNow));   // 15 min: refresh
}

void TestSyncStrategy::statusBasedRefreshesOftenWhenDepartingSoon()
{
    StatusBasedStrategy strategy;
    QVERIFY(strategy.shouldRefresh(makeFlight("SCHEDULED", 3, 60), kNow));    // departs in 1 hour
}

void TestSyncStrategy::statusBasedWaitsWhenDepartureIsFar()
{
    StatusBasedStrategy strategy;
    QVERIFY(!strategy.shouldRefresh(makeFlight("SCHEDULED", 5, 2 * 24 * 60), kNow));  // in 2 days
}

void TestSyncStrategy::unknownAgeAlwaysRefreshes()
{
    Flight flight = makeFlight("ARRIVED", 0, -120);
    flight.fetchedAt = QDateTime();   // unknown

    StatusBasedStrategy strategy;
    QVERIFY(strategy.shouldRefresh(flight, kNow));
}

QTEST_APPLESS_MAIN(TestSyncStrategy)
#include "test_sync_strategy.moc"