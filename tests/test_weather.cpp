#include "model/Weather.h"

#include <QFile>
#include <QJsonDocument>
#include <QtTest>

class TestWeather : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    void parsesOpenMeteoResponse();
    void usesTheLocalTimeZone();
    void findsTheClosestHour();
    void returnsNothingOutsideTheForecast();
    void describesWeatherCodes();

private:
    WeatherReport m_report;
};

void TestWeather::initTestCase()
{
    QFile file(QStringLiteral(TESTDATA_DIR "/openmeteo_lhr.json"));
    QVERIFY(file.open(QIODevice::ReadOnly));

    const auto report = WeatherReport::fromOpenMeteoJson(
        QJsonDocument::fromJson(file.readAll()).object(), "LHR");
    QVERIFY(report.has_value());
    m_report = *report;
}

void TestWeather::parsesOpenMeteoResponse()
{
    QCOMPARE(m_report.locationKey, QString("LHR"));
    QCOMPARE(m_report.hourly.size(), 96);
    QCOMPARE(m_report.daily.size(), 4);
    QVERIFY(m_report.weatherCode >= 0);
}

void TestWeather::usesTheLocalTimeZone()
{
    const int offset = m_report.hourly.first().time.offsetFromUtc();
    QVERIFY(offset == 0 || offset == 3600);
}

void TestWeather::findsTheClosestHour()
{
    const HourlyWeather& third = m_report.hourly.at(2);
    const auto found = m_report.hourAt(third.time.addSecs(20 * 60));

    QVERIFY(found.has_value());
    QCOMPARE(found->time, third.time);
}

void TestWeather::returnsNothingOutsideTheForecast()
{
    const QDateTime farAway = m_report.hourly.last().time.addDays(14);
    QVERIFY(!m_report.hourAt(farAway).has_value());
}

void TestWeather::describesWeatherCodes()
{
    QCOMPARE(describeWeather(0).text, QString("Clear sky"));
    QCOMPARE(describeWeather(63).text, QString("Rain"));
    QCOMPARE(describeWeather(95).text, QString("Thunderstorm"));
    QCOMPARE(describeWeather(1234).text, QString("Unknown"));
}

QTEST_APPLESS_MAIN(TestWeather)
#include "test_weather.moc"