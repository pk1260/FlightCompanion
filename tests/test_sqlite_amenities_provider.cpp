#include "amenities/SqliteAmenitiesProvider.h"

#include <QStringList>
#include <QTemporaryDir>
#include <QtTest>
#include <memory>

namespace {

QStringList codesOf(const QList<Amenity>& amenities)
{
    QStringList codes;
    for (const auto& amenity : amenities)
        codes << amenity.code;
    return codes;
}

}

class TestSqliteAmenitiesProvider : public QObject {
    Q_OBJECT

private slots:
    void init();

    void opensDatabase();
    void returnsAmenitiesForKnownAircraft();
    void groupsSimilarAircraftInOneProfile();
    void unknownAircraftFallsBackToHaul();
    void longHaulHasEntertainment();
    void mediumHaulHasNoEntertainment();
    void fillsDatabaseOnlyOnce();

private:
    QString dbPath() const { return m_tempDir->filePath("amenities.db"); }

    std::unique_ptr<QTemporaryDir> m_tempDir;
};

void TestSqliteAmenitiesProvider::init()
{
    m_tempDir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_tempDir->isValid());
}

void TestSqliteAmenitiesProvider::opensDatabase()
{
    SqliteAmenitiesProvider provider(dbPath());
    QVERIFY(provider.isOpen());
}

void TestSqliteAmenitiesProvider::returnsAmenitiesForKnownAircraft()
{
    SqliteAmenitiesProvider provider(dbPath());
    const auto codes = codesOf(provider.amenitiesFor("32Q", "MEDIUM", "ECONOMY"));

    QVERIFY(codes.contains("SNACK"));
    QVERIFY(codes.contains("SEAT_STANDARD"));
}

void TestSqliteAmenitiesProvider::groupsSimilarAircraftInOneProfile()
{
    SqliteAmenitiesProvider provider(dbPath());
    QCOMPARE(provider.amenitiesFor("73W", "MEDIUM", "ECONOMY"),
             provider.amenitiesFor("73J", "MEDIUM", "ECONOMY"));
}

void TestSqliteAmenitiesProvider::unknownAircraftFallsBackToHaul()
{
    SqliteAmenitiesProvider provider(dbPath());

    QVERIFY(codesOf(provider.amenitiesFor("XXX", "LONG", "ECONOMY")).contains("IFE"));

    QVERIFY(codesOf(provider.amenitiesFor("XXX", "MEDIUM", "ECONOMY")).contains("SNACK"));
}

void TestSqliteAmenitiesProvider::longHaulHasEntertainment()
{
    SqliteAmenitiesProvider provider(dbPath());
    QVERIFY(!provider.entertainmentFor("LONG").isEmpty());
}

void TestSqliteAmenitiesProvider::mediumHaulHasNoEntertainment()
{
    SqliteAmenitiesProvider provider(dbPath());
    QVERIFY(provider.entertainmentFor("MEDIUM").isEmpty());
}

void TestSqliteAmenitiesProvider::fillsDatabaseOnlyOnce()
{
    qsizetype firstCount = 0;
    {
        SqliteAmenitiesProvider provider(dbPath());
        firstCount = provider.amenitiesFor("32Q", "MEDIUM", "ECONOMY").size();
    }

    SqliteAmenitiesProvider reopened(dbPath());
    QCOMPARE(reopened.amenitiesFor("32Q", "MEDIUM", "ECONOMY").size(), firstCount);
}

QTEST_GUILESS_MAIN(TestSqliteAmenitiesProvider)
#include "test_sqlite_amenities_provider.moc"