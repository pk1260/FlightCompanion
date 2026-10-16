#include "amenities/SqliteAmenitiesProvider.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>
#include <QUuid>

namespace {

struct CategoryRow { const char* code; const char* label; };
struct AmenityRow { const char* code; const char* label; const char* description; const char* category; };
struct AircraftTypeRow { const char* code; const char* name; const char* profile; };
struct ProfileAmenityRow { const char* profile; const char* cabinClass; const char* amenityCode; };
struct EntertainmentRow { const char* haul; const char* category; const char* title; };

constexpr AircraftTypeRow kAircraftTypes[] = {
    {"E75", "Embraer 175",           "REGIONAL"},
    {"E90", "Embraer 190",           "REGIONAL"},
    {"E95", "Embraer 195",           "REGIONAL"},
    {"295", "Embraer 195-E2",        "REGIONAL"},
    {"73W", "Boeing 737-700",        "NARROWBODY"},
    {"73H", "Boeing 737-800",        "NARROWBODY"},
    {"73J", "Boeing 737-900",        "NARROWBODY"},
    {"32Q", "Airbus A321neo",        "NARROWBODY"},
    {"332", "Airbus A330-200",       "WIDEBODY"},
    {"333", "Airbus A330-300",       "WIDEBODY"},
    {"359", "Airbus A350-900",      "WIDEBODY"},
    {"772", "Boeing 777-200ER",     "WIDEBODY"},
    {"77W", "Boeing 777-300ER",     "WIDEBODY"},
    {"789", "Boeing 787-9",         "WIDEBODY"},
    {"781", "Boeing 787-10",        "WIDEBODY"},
};

constexpr ProfileAmenityRow kProfileAmenities[] = {
    {"REGIONAL",   "ECONOMY",  "SEAT_STANDARD"}, {"REGIONAL",   "ECONOMY",  "SNACK"},
    {"REGIONAL",   "BUSINESS", "SEAT_STANDARD"}, {"REGIONAL",   "BUSINESS", "MEAL"},
    {"NARROWBODY", "ECONOMY",  "USB"},   {"NARROWBODY", "ECONOMY",  "STREAMING"}, {"NARROWBODY", "ECONOMY",  "SEAT_STANDARD"}, {"NARROWBODY", "ECONOMY",  "SNACK"},
    {"NARROWBODY", "BUSINESS", "POWER"}, {"NARROWBODY", "BUSINESS", "USB"},       {"NARROWBODY", "BUSINESS", "STREAMING"},     {"NARROWBODY", "BUSINESS", "SEAT_RECLINER"}, {"NARROWBODY", "BUSINESS", "MEAL"},
    {"WIDEBODY",  "ECONOMY",  "POWER"}, {"WIDEBODY",   "ECONOMY",  "USB"}, {"WIDEBODY",   "ECONOMY",  "IFE"}, {"WIDEBODY",   "ECONOMY",  "SEAT_STANDARD"},  {"WIDEBODY",   "ECONOMY",  "MEAL"},
    {"WIDEBODY",  "BUSINESS", "POWER"}, {"WIDEBODY",   "BUSINESS", "USB"}, {"WIDEBODY",   "BUSINESS", "IFE"}, {"WIDEBODY",   "BUSINESS", "SEAT_FULL_FLAT"}, {"WIDEBODY",   "BUSINESS", "MEAL"},
};

constexpr CategoryRow kCategories[] = {
    {"EQUIPMENT",     "Comfort"},
    {"SEAT",          "Seat"},
    {"CATERING",      "Food and drinks"},
    {"ENTERTAINMENT", "Entertainment"},
};

constexpr AmenityRow kAmenities[] = {
    {"POWER",          "Power outlet",             "A power outlet at your seat.",                               "EQUIPMENT"},
    {"USB",            "USB port",                 "A USB port to charge your phone.",                           "EQUIPMENT"},
    {"IFE",            "Backseat screen",          "A personal screen with films, series and music.",           "ENTERTAINMENT"},
    {"STREAMING",      "Streaming to your device", "Watch on your own phone or tablet via the on-board network.", "ENTERTAINMENT"},
    {"SEAT_STANDARD",  "Standard seat",            "A standard economy seat.",                                   "SEAT"},
    {"SEAT_RECLINER",  "Reclining seat",           "A seat with extra recline and legroom.",                     "SEAT"},
    {"SEAT_FULL_FLAT", "Full flat bed",            "A seat that converts into a fully flat bed.",                "SEAT"},
    {"SNACK",          "Snack and drink",          "A snack and a drink are served.",                            "CATERING"},
    {"MEAL",           "Hot meal",                 "A hot meal and drinks are served.",                          "CATERING"},
};

constexpr EntertainmentRow kEntertainment[] = {
    {"LONG", "MOVIES",    "The Long Way North (drama)"},
    {"LONG", "MOVIES",    "Harbour Lights (comedy)"},
    {"LONG", "MOVIES",    "Above the Clouds (documentary)"},
    {"LONG", "TV_SERIES", "City of Canals, season 1"},
    {"LONG", "TV_SERIES", "Kitchen Atlas, season 2"},
    {"LONG", "MUSIC",     "Dutch Classics playlist"},
    {"LONG", "MUSIC",     "Calm Skies playlist"},
};

}

SqliteAmenitiesProvider::SqliteAmenitiesProvider(const QString& filePath)
    : m_connectionName(QUuid::createUuid().toString())
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());

    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    db.setDatabaseName(filePath);

    if (!db.open()) {
        qWarning() << "Cannot open amenities database:" << db.lastError().text();
        return;
    }

    if (createTables())
        seedIfEmpty();
}

SqliteAmenitiesProvider::~SqliteAmenitiesProvider()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName);
        db.close();
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool SqliteAmenitiesProvider::isOpen() const
{
    return QSqlDatabase::database(m_connectionName).isOpen();
}

bool SqliteAmenitiesProvider::createTables()
{
    const QStringList statements{
        R"(
            CREATE TABLE IF NOT EXISTS categories (
                code  TEXT PRIMARY KEY,
                label TEXT NOT NULL
            )
        )",
        R"(
            CREATE TABLE IF NOT EXISTS amenities (
                code        TEXT PRIMARY KEY,
                label       TEXT NOT NULL,
                description TEXT,
                category    TEXT NOT NULL REFERENCES categories(code)
            )
        )",
        R"(
            CREATE TABLE IF NOT EXISTS aircraft_types (
                code    TEXT PRIMARY KEY,
                name    TEXT NOT NULL,
                profile TEXT NOT NULL
            )
        )",
        R"(
            CREATE TABLE IF NOT EXISTS profile_amenities (
                profile      TEXT NOT NULL,
                cabin_class  TEXT NOT NULL,
                amenity_code TEXT NOT NULL REFERENCES amenities(code),
                PRIMARY KEY (profile, cabin_class, amenity_code)
            )
        )",
        R"(
            CREATE TABLE IF NOT EXISTS entertainment (
                id       INTEGER PRIMARY KEY AUTOINCREMENT,
                haul     TEXT NOT NULL,
                category TEXT NOT NULL,
                title    TEXT NOT NULL
            )
        )"
    };

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    for (const QString& statement : statements) {
        if (!query.exec(statement)) {
            qWarning() << "Cannot create amenities table:" << query.lastError().text();
            return false;
        }
    }
    return true;
}

bool SqliteAmenitiesProvider::seedIfEmpty()
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);

    QSqlQuery count(db);
    if (!count.exec("SELECT COUNT(*) FROM amenities") || !count.next())
        return false;
    if (count.value(0).toInt() > 0)
        return true;

    if (!db.transaction())
        return false;

    QSqlQuery query(db);
    const auto failed = [&] {
        qWarning() << "Cannot fill amenities database:" << query.lastError().text();
        db.rollback();
        return false;
    };

    query.prepare("INSERT INTO categories (code, label) VALUES (:code, :label)");
    for (const auto& row : kCategories) {
        query.bindValue(":code", QString::fromUtf8(row.code));
        query.bindValue(":label", QString::fromUtf8(row.label));
        if (!query.exec())
            return failed();
    }

    query.prepare("INSERT INTO amenities (code, label, description, category) "
                  "VALUES (:code, :label, :description, :category)");
    for (const auto& row : kAmenities) {
        query.bindValue(":code", QString::fromUtf8(row.code));
        query.bindValue(":label", QString::fromUtf8(row.label));
        query.bindValue(":description", QString::fromUtf8(row.description));
        query.bindValue(":category", QString::fromUtf8(row.category));
        if (!query.exec())
            return failed();
    }

    query.prepare("INSERT INTO aircraft_types (code, name, profile) "
            "VALUES (:code, :name, :profile)");
    for (const auto& row : kAircraftTypes) {
        query.bindValue(":code", QString::fromUtf8(row.code));
        query.bindValue(":name", QString::fromUtf8(row.name));
        query.bindValue(":profile", QString::fromUtf8(row.profile));
        if (!query.exec())
            return failed();
    }

    query.prepare("INSERT INTO profile_amenities (profile, cabin_class, amenity_code) "
            "VALUES (:profile, :cabin, :amenity)");
    for (const auto& row : kProfileAmenities) {
        query.bindValue(":profile", QString::fromUtf8(row.profile));
        query.bindValue(":cabin", QString::fromUtf8(row.cabinClass));
        query.bindValue(":amenity", QString::fromUtf8(row.amenityCode));
        if (!query.exec())
            return failed();
    }

    query.prepare("INSERT INTO entertainment (haul, category, title) "
                  "VALUES (:haul, :category, :title)");
    for (const auto& row : kEntertainment) {
        query.bindValue(":haul", QString::fromUtf8(row.haul));
        query.bindValue(":category", QString::fromUtf8(row.category));
        query.bindValue(":title", QString::fromUtf8(row.title));
        if (!query.exec())
            return failed();
    }

    return db.commit();
}

QList<Amenity> SqliteAmenitiesProvider::amenitiesFor(const QString& aircraftTypeCode,
    const QString& haul,
    const QString& cabinClass) const
{
    QList<Amenity> result;
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);


    QString profile;
    QSqlQuery typeQuery(db);
    typeQuery.prepare("SELECT profile FROM aircraft_types WHERE code = :code");
    typeQuery.bindValue(":code", aircraftTypeCode);
    if (typeQuery.exec() && typeQuery.next())
        profile = typeQuery.value(0).toString();

    if (profile.isEmpty())
        profile = (haul == "LONG") ? "WIDEBODY" : "NARROWBODY";


    QSqlQuery query(db);
    query.prepare(
        "SELECT a.code, a.label, a.description, a.category "
        "FROM profile_amenities pa "
        "JOIN amenities a ON a.code = pa.amenity_code "
        "WHERE pa.profile = :profile AND pa.cabin_class = :cabin "
        "ORDER BY a.category, a.code");
    query.bindValue(":profile", profile);
    query.bindValue(":cabin", cabinClass);

    if (!query.exec())
        return result;

    while (query.next()) {
        result.append({
            .code        = query.value(0).toString(),
            .label       = query.value(1).toString(),
            .description = query.value(2).toString(),
            .category    = query.value(3).toString(),
            });
    }

    return result;
}

QList<EntertainmentItem> SqliteAmenitiesProvider::entertainmentFor(const QString& haul) const
{
    QList<EntertainmentItem> result;

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("SELECT category, title FROM entertainment "
                  "WHERE haul = :haul ORDER BY category, title");
    query.bindValue(":haul", haul);

    if (!query.exec())
        return result;

    while (query.next())
        result.append({.category = query.value(0).toString(), .title = query.value(1).toString()});

    return result;
}