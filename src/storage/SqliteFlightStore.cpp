#include "storage/SqliteFlightStore.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

namespace {

QString toText(const QJsonObject& obj)
{
    return QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
}

std::optional<Flight> fromText(const QString& text)
{
    return Flight::fromJson(QJsonDocument::fromJson(text.toUtf8()).object());
}

}

SqliteFlightStore::SqliteFlightStore(const QString& filePath, WriteMode writeMode)
    : m_connectionName(QUuid::createUuid().toString()), m_writeMode(writeMode)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());

    QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    db.setDatabaseName(filePath);

    if (!db.open()) {
        qWarning() << "Cannot open database:" << db.lastError().text();
        return;
    }
    createTable();
}

SqliteFlightStore::~SqliteFlightStore()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_connectionName);
        db.close();
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool SqliteFlightStore::isOpen() const
{
    return QSqlDatabase::database(m_connectionName).isOpen();
}

bool SqliteFlightStore::createTable()
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    const bool ok = query.exec(
        "CREATE TABLE IF NOT EXISTS flights ("
        "  id            TEXT PRIMARY KEY,"
        "  carrier       TEXT NOT NULL,"
        "  number        INTEGER NOT NULL,"
        "  schedule_date TEXT NOT NULL,"
        "  status        TEXT,"
        "  fetched_at    TEXT,"
        "  data          TEXT NOT NULL"
        ")");

    if (!ok)
        qWarning() << "Cannot create table:" << query.lastError().text();
    return ok;
}

bool SqliteFlightStore::save(const Flight& flight)
{
    if (flight.id.isEmpty())
        return false;

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare(
        "INSERT OR REPLACE INTO flights "
        "  (id, carrier, number, schedule_date, status, fetched_at, data) "
        "VALUES (:id, :carrier, :number, :scheduleDate, :status, :fetchedAt, :data)");

    query.bindValue(":id", flight.id);
    query.bindValue(":carrier", flight.carrier);
    query.bindValue(":number", flight.number);
    query.bindValue(":scheduleDate", flight.scheduleDate.toString(Qt::ISODate));
    query.bindValue(":status", flight.status);
    query.bindValue(":fetchedAt", flight.fetchedAt.toString(Qt::ISODateWithMs));
    query.bindValue(":data", toText(flight.toJson()));

    if (!query.exec()) {
        qWarning() << "Cannot save flight:" << query.lastError().text();
        return false;
    }
    return true;
}

bool SqliteFlightStore::saveAll(const QList<Flight>& flights)
{
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    const bool useTransaction = (m_writeMode == WriteMode::Transaction);

    if (useTransaction && !db.transaction())
        return false;

    for (const auto& flight : flights) {
        if (!save(flight)) {
            if (useTransaction)
                db.rollback();
            return false;
        }
    }

    return useTransaction ? db.commit() : true;
}

std::optional<Flight> SqliteFlightStore::load(const QString& id) const
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("SELECT data FROM flights WHERE id = :id");
    query.bindValue(":id", id);

    if (!query.exec() || !query.next())
        return std::nullopt;

    return fromText(query.value(0).toString());
}

QList<Flight> SqliteFlightStore::all() const
{
    QList<Flight> flights;

    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    if (!query.exec("SELECT data FROM flights ORDER BY schedule_date, id"))
        return flights;

    while (query.next())
        if (auto flight = fromText(query.value(0).toString()))
            flights.append(*flight);

    return flights;
}

bool SqliteFlightStore::remove(const QString& id)
{
    QSqlQuery query(QSqlDatabase::database(m_connectionName));
    query.prepare("DELETE FROM flights WHERE id = :id");
    query.bindValue(":id", id);

    return query.exec() && query.numRowsAffected() > 0;
}