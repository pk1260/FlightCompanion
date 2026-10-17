#pragma once

#include "model/Flight.h"

#include <QDateTime>
#include <QString>

class SyncStrategy {
public:
    virtual ~SyncStrategy() = default;

    virtual QString name() const = 0;
    virtual bool shouldRefresh(const Flight& stored, const QDateTime& now) const = 0;
};

class AlwaysRefreshStrategy : public SyncStrategy {
public:
    QString name() const override { return "always_refresh"; }
    bool shouldRefresh(const Flight&, const QDateTime&) const override { return true; }
};

class TimeBasedStrategy : public SyncStrategy {
public:
    explicit TimeBasedStrategy(qint64 ttlSeconds = 5 * 60) : m_ttlSeconds(ttlSeconds) {}

    QString name() const override { return "time_based_cache"; }
    bool shouldRefresh(const Flight& stored, const QDateTime& now) const override;

private:
    qint64 m_ttlSeconds;
};

class ManualRefreshStrategy : public SyncStrategy {
public:
    QString name() const override { return "manual_refresh"; }
    bool shouldRefresh(const Flight&, const QDateTime&) const override { return false; }
};

class StatusBasedStrategy : public SyncStrategy {
public:
    QString name() const override { return "status_based_cache"; }
    bool shouldRefresh(const Flight& stored, const QDateTime& now) const override;

    static qint64 ttlFor(const Flight& flight, const QDateTime& now);
};