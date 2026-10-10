#include "model/Flight.h"
#include "storage/CborFlightStore.h"
#include "storage/JsonFlightStore.h"
#include "storage/SqliteFlightStore.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTextStream>

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <numeric>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kRepetitions = 20;
const QList<int> kSizes{1, 10, 100, 1000};

// One storage variant to measure
struct Variant {
    QString name;
    QString fileName;
    std::function<std::unique_ptr<FlightStore>(const QString&)> create;
};

struct Stats {
    double mean = 0;
    double median = 0;
    double min = 0;
    double max = 0;
};

Stats summarize(std::vector<double> values)
{
    std::sort(values.begin(), values.end());
    const size_t n = values.size();
    const double sum = std::accumulate(values.begin(), values.end(), 0.0);
    const double median = (n % 2 == 1) ? values[n / 2]
                                       : (values[n / 2 - 1] + values[n / 2]) / 2.0;
    return {sum / n, median, values.front(), values.back()};
}

// Runs a piece of code and returns how long it took, in microseconds
template <typename Fn>
double measureMicros(Fn&& fn)
{
    const auto start = Clock::now();
    fn();
    const auto end = Clock::now();
    return std::chrono::duration<double, std::micro>(end - start).count();
}

Flight loadTemplateFlight()
{
    QFile file(QStringLiteral(TESTDATA_DIR "/kl1001_2026-06-06.json"));
    if (!file.open(QIODevice::ReadOnly))
        qFatal("Cannot open test data file");

    const auto doc = QJsonDocument::fromJson(file.readAll());
    const auto first = doc.object()["operationalFlights"].toArray().first().toObject();

    const auto flight = Flight::fromKlmJson(first);
    if (!flight)
        qFatal("Test data could not be parsed");
    return *flight;
}

// Copies the template flight, each copy with its own number and id
QList<Flight> makeFlights(const Flight& templateFlight, int count)
{
    QList<Flight> flights;
    flights.reserve(count);
    for (int i = 0; i < count; ++i) {
        Flight flight = templateFlight;
        flight.number = 10000 + i;
        flight.id = QString("%1+%2+%3")
                        .arg(flight.scheduleDate.toString("yyyyMMdd"), flight.carrier)
                        .arg(flight.number);
        flights.append(flight);
    }
    return flights;
}

} // namespace

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);   // needed so Qt can load the SQLite driver

    const Flight templateFlight = loadTemplateFlight();

    const std::vector<Variant> variants{
        {"json", "flights.json", [](const QString& path) -> std::unique_ptr<FlightStore> {
             return std::make_unique<JsonFlightStore>(path);
         }},
        {"cbor", "flights.cbor", [](const QString& path) -> std::unique_ptr<FlightStore> {
             return std::make_unique<CborFlightStore>(path);
         }},
        {"sqlite", "flights.db", [](const QString& path) -> std::unique_ptr<FlightStore> {
             return std::make_unique<SqliteFlightStore>(path, SqliteFlightStore::WriteMode::RowByRow);
         }},
        {"sqlite_tx", "flights.db", [](const QString& path) -> std::unique_ptr<FlightStore> {
             return std::make_unique<SqliteFlightStore>(path, SqliteFlightStore::WriteMode::Transaction);
         }},
    };

    QFile csvFile("storage_benchmark.csv");
    if (!csvFile.open(QIODevice::WriteOnly | QIODevice::Text))
        qFatal("Cannot create storage_benchmark.csv");

    QTextStream csv(&csvFile);
    QTextStream out(stdout);
    csv << "store,flights,operation,mean_us,median_us,min_us,max_us,file_bytes\n";

    for (const auto& variant : variants) {
        for (int size : kSizes) {
            const QList<Flight> flights = makeFlights(templateFlight, size);
            const Flight middle = flights.at(size / 2);
            Flight updated = middle;
            updated.status = "DELAYED";

            std::vector<double> writeTimes, loadAllTimes, findTimes, updateTimes, removeTimes;
            qint64 fileBytes = 0;

            for (int run = 0; run < kRepetitions; ++run) {
                QTemporaryDir dir;   // fresh, empty folder for every run
                const QString path = dir.filePath(variant.fileName);

                // 1. Write all flights into an empty store
                {
                    auto store = variant.create(path);
                    writeTimes.push_back(measureMicros([&] { store->saveAll(flights); }));
                }
                fileBytes = QFileInfo(path).size();

                // 2. Open the store again and read all flights (like starting the app)
                std::unique_ptr<FlightStore> store;
                loadAllTimes.push_back(measureMicros([&] {
                    store = variant.create(path);
                    const auto all = store->all();
                    Q_UNUSED(all);
                }));

                // 3. Find one flight by id
                findTimes.push_back(measureMicros([&] {
                    const auto found = store->load(middle.id);
                    Q_UNUSED(found);
                }));

                // 4. Update one flight
                updateTimes.push_back(measureMicros([&] { store->save(updated); }));

                // 5. Remove one flight
                removeTimes.push_back(measureMicros([&] { store->remove(middle.id); }));
            }

            const auto report = [&](const QString& operation, const std::vector<double>& times) {
                const Stats s = summarize(times);
                csv << variant.name << ',' << size << ',' << operation << ','
                    << s.mean << ',' << s.median << ',' << s.min << ',' << s.max << ','
                    << fileBytes << '\n';
                out << QString("%1 %2 %3 median %4 us")
                           .arg(variant.name, -10)
                           .arg(size, 5)
                           .arg(operation, -11)
                           .arg(s.median, 0, 'f', 1)
                    << '\n';
                out.flush();
            };

            report("write", writeTimes);
            report("load_all", loadAllTimes);
            report("find_one", findTimes);
            report("update_one", updateTimes);
            report("remove_one", removeTimes);
        }
    }

    out << "\nResults written to " << QFileInfo(csvFile).absoluteFilePath() << '\n';
    return 0;
}