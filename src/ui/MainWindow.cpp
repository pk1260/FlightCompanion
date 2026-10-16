#include "ui/MainWindow.h"
#include "service/FlightService.h"
#include "storage/FlightStore.h"
#include "amenities/AmenitiesProvider.h"

#include <QDateEdit>
#include <QDateTime>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QStatusBar>
#include <QStringList>
#include <QTabWidget>

namespace {

QString formatTime(const QDateTime& time)
{
    return time.isValid() ? time.toString("dd-MM HH:mm") : "-";
}

QString formatStop(const QString& title, const FlightStop& stop)
{
    QString html = QString("<h3>%1: %2 (%3)</h3>")
                       .arg(title, stop.airportName.toHtmlEscaped(), stop.airportCode);

    html += QString("Scheduled: %1<br>").arg(formatTime(stop.scheduled));

    if (stop.latest.isValid())
        html += QString("Latest: <b>%1</b><br>").arg(formatTime(stop.latest));

    if (!stop.gate.isEmpty())
        html += QString("Gate: %1<br>").arg(stop.gate.toHtmlEscaped());

    if (!stop.terminal.isEmpty())
        html += QString("Terminal: %1<br>").arg(stop.terminal.toHtmlEscaped());

    return html;
}

QString formatOnboard(const FlightLeg& leg, const QString& haul, const AmenitiesProvider* provider)
{
    QString html = "<h3>On board</h3>";

    QStringList facts;
    if (!leg.aircraftType.isEmpty())
        facts << leg.aircraftType.toHtmlEscaped();
    facts << (leg.wifiEnabled ? "Wi-Fi available" : "No Wi-Fi");
    html += "<p>" + facts.join(" &middot; ") + "</p>";

    if (!provider)
        return html;

    bool anyAmenities = false;
    for (const QString& cabin : {QStringLiteral("ECONOMY"), QStringLiteral("BUSINESS")}) {
        const auto amenities = provider->amenitiesFor(leg.aircraftTypeCode, haul, cabin);
        if (amenities.isEmpty())
            continue;
        anyAmenities = true;

        QStringList labels;
        for (const auto& amenity : amenities)
            labels << amenity.label.toHtmlEscaped();

        html += QString("<p><b>%1</b><br>%2</p>")
                    .arg(cabin == "ECONOMY" ? "Economy" : "Business", labels.join(" &middot; "));
    }
    if (!anyAmenities)
        html += "<p><i>No on-board information for this aircraft type.</i></p>";

    const auto items = provider->entertainmentFor(haul);
    if (items.isEmpty()) {
        html += "<p><i>No backseat entertainment on this flight.</i></p>";
    } else {
        QStringList titles;
        for (const auto& item : items)
            titles << item.title.toHtmlEscaped();
        html += "<p><b>Entertainment</b><br>" + titles.join("<br>") + "</p>";
    }

    return html;
}

QString formatFlight(const Flight& flight, const AmenitiesProvider* amenities = nullptr)
{
    QString html = QString("<h2>%1%2 &mdash; %3</h2>")
                       .arg(flight.carrier)
                       .arg(flight.number)
                       .arg(flight.statusText.toHtmlEscaped());

    for (const auto& leg : flight.legs) {
        html += formatStop("Departure", leg.departure);
        html += formatStop("Arrival", leg.arrival);
        html += formatOnboard(leg, flight.haul, amenities);

        for (const auto& reason : leg.delayReasons)
            html += QString("<p><i>%1</i></p>").arg(reason.toHtmlEscaped());
    }
    return html;
}

QString savedBanner(const Flight& flight)
{
    return QString("<p style='color:#5b6b7f;'><i>Saved flight &middot; last updated %1</i></p>")
        .arg(flight.fetchedAt.toLocalTime().toString("dd-MM-yyyy HH:mm"));
}

QString offlineBanner(const Flight& flight)
{
    return QString("<p style='color:#b45309;'><b>Offline</b> &middot; showing the saved version "
                   "&middot; last updated %1</p>")
        .arg(flight.fetchedAt.toLocalTime().toString("dd-MM-yyyy HH:mm"));
}

QString listLabel(const Flight& flight)
{
    QString route;
    if (!flight.legs.isEmpty())
        route = flight.legs.first().departure.airportCode + " -> "
              + flight.legs.last().arrival.airportCode;

    return QString("%1%2  %3  %4")
        .arg(flight.carrier)
        .arg(flight.number)
        .arg(route, flight.scheduleDate.toString("dd-MM-yyyy"));
}

}

MainWindow::MainWindow(FlightService* service, FlightStore* store,
    const AmenitiesProvider* amenities, QWidget* parent)
: QMainWindow(parent), m_service(service), m_store(store), m_amenities(amenities)
{
    auto* splitter = new QSplitter(this);
    splitter->addWidget(createSidebar());
    splitter->addWidget(createMainArea());
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({220, 680});

    setCentralWidget(splitter);
    setWindowTitle("Flight Companion");
    resize(900, 600);

    // Searching
    connect(m_fetchButton, &QPushButton::clicked, this, &MainWindow::onSearchRequested);
    connect(m_flightInput, &QLineEdit::returnPressed, this, &MainWindow::onSearchRequested);
    connect(m_service, &FlightService::flightsReady, this, &MainWindow::onFlightsReady);
    connect(m_service, &FlightService::searchFailed, this, &MainWindow::onSearchFailed);
    // Saved flights
    connect(m_saveButton, &QPushButton::clicked, this, &MainWindow::onSaveClicked);
    connect(m_removeButton, &QPushButton::clicked, this, &MainWindow::onRemoveClicked);
    connect(m_savedList, &QListWidget::itemClicked, this, &MainWindow::onSavedFlightClicked);
    connect(m_savedList, &QListWidget::itemSelectionChanged, this, [this] {
        m_removeButton->setEnabled(m_savedList->currentItem() != nullptr);
    });

    refreshSavedList();
}

QWidget* MainWindow::createSidebar()
{
    auto* sidebar = new QWidget(this);
    auto* layout = new QVBoxLayout(sidebar);

    m_savedList = new QListWidget(sidebar);
    m_removeButton = new QPushButton("Remove", sidebar);
    m_removeButton->setEnabled(false);

    layout->addWidget(new QLabel("<b>Saved flights</b>", sidebar));
    layout->addWidget(m_savedList);
    layout->addWidget(m_removeButton);

    return sidebar;
}

QWidget* MainWindow::createMainArea()
{
    auto* area = new QWidget(this);
    auto* layout = new QVBoxLayout(area);
    auto* searchRow = new QHBoxLayout;

    m_flightInput = new QLineEdit(area);
    m_flightInput->setPlaceholderText("Flight number, e.g. KL1001");

    m_dateInput = new QDateEdit(QDate::currentDate(), area);
    m_dateInput->setCalendarPopup(true);
    m_dateInput->setDisplayFormat("dd-MM-yyyy");

    m_fetchButton = new QPushButton("Search", area);

    m_summary = new QTextBrowser(area);
    m_rawJson = new QPlainTextEdit(area);
    m_rawJson->setReadOnly(true);

    m_tabs = new QTabWidget(area);
    m_tabs->addTab(m_summary, "Flight");
    m_tabs->addTab(m_rawJson, "Raw JSON");

    m_saveButton = new QPushButton("Save flight", area);
    m_saveButton->setEnabled(false);

    searchRow->addWidget(m_flightInput);
    searchRow->addWidget(m_dateInput);
    searchRow->addWidget(m_fetchButton);

    layout->addLayout(searchRow);
    layout->addWidget(m_tabs);
    layout->addWidget(m_saveButton);

    return area;
}

void MainWindow::onSearchRequested()
{
    static const QRegularExpression pattern(R"(^\s*([A-Za-z0-9]{2})\s*(\d{1,4})\s*$)");
    const auto match = pattern.match(m_flightInput->text());
    if (!match.hasMatch()) {
        m_summary->setPlainText("Please enter a valid flight number, for example KL1001.");
        return;
    }

    const QString carrier = match.captured(1).toUpper();
    const int number = match.captured(2).toInt();
    const QDate date = m_dateInput->date();

    m_summary->setPlainText(QString("Searching %1%2 on %3...")
                                .arg(carrier)
                                .arg(number)
                                .arg(date.toString("dd-MM-yyyy")));
    m_fetchButton->setEnabled(false);
    m_saveButton->setEnabled(false);

    m_service->search(carrier, number, date);
}

void MainWindow::onFlightsReady(const QList<Flight>& flights, const QByteArray& rawJson,
                                FlightService::Source source)
{

    const bool fromCache = (source == FlightService::Source::Cache);

    m_fetchButton->setEnabled(true);
    m_currentFlights = flights;
    m_saveButton->setEnabled(!flights.isEmpty() && !fromCache);

    if (fromCache) {
        m_rawJson->setPlainText("Offline: no data was received from the KLM API.");
    } else {
        const auto doc = QJsonDocument::fromJson(rawJson);
        m_rawJson->setPlainText(QString::fromUtf8(doc.toJson(QJsonDocument::Indented)));
    }

    if (flights.isEmpty()) {
        m_summary->setPlainText("No flight found for this number and date.");
    } else {
        QString html;
        for (const auto& flight : flights) {
            if (fromCache) {
                html += offlineBanner(flight);
            }
            html += formatFlight(flight, m_amenities) + "<hr>";
        }
        m_summary->setHtml(html);
    }

    m_tabs->setCurrentWidget(m_summary);

    if (fromCache) {
        statusBar()->showMessage("Offline: showing saved data");
    } else {
        statusBar()->showMessage(QString("Received %1 bytes, last updated %2")
                                     .arg(rawJson.size())
                                     .arg(QTime::currentTime().toString("HH:mm:ss")));
        refreshSavedList();
    }
}

void MainWindow::onSearchFailed(const QString& message)
{
    m_fetchButton->setEnabled(true);
    m_currentFlights.clear();
    m_saveButton->setEnabled(false);
    m_summary->setPlainText(message);
}

void MainWindow::onSaveClicked()
{
    if (m_currentFlights.isEmpty())
        return;

    for (const auto& flight : m_currentFlights) {
        if (!m_store->save(flight)) {
            QMessageBox::warning(this, "Flight Companion", "The flight could not be saved.");
            return;
        }
    }

    refreshSavedList(m_currentFlights.first().id);
    statusBar()->showMessage(QString("Saved %1 flight(s)").arg(m_currentFlights.size()));
}

void MainWindow::onRemoveClicked()
{
    auto* item = m_savedList->currentItem();
    if (!item)
        return;

    const auto answer = QMessageBox::question(
        this, "Remove flight",
        QString("Remove %1 from your saved flights?").arg(item->text()));
    if (answer != QMessageBox::Yes)
        return;

    const QString id = item->data(Qt::UserRole).toString();
    if (!m_store->remove(id)) {
        QMessageBox::warning(this, "Flight Companion", "The flight could not be removed.");
        return;
    }

    refreshSavedList();
    m_summary->clear();
    m_rawJson->clear();
    statusBar()->showMessage("Flight removed");
}

void MainWindow::onSavedFlightClicked(QListWidgetItem* item)
{
    const QString id = item->data(Qt::UserRole).toString();
    const auto flight = m_store->load(id);
    if (!flight) {
        m_summary->setPlainText("This flight could not be loaded.");
        return;
    }

    m_currentFlights.clear();
    m_saveButton->setEnabled(false);

    m_rawJson->setPlainText(
        QString::fromUtf8(QJsonDocument(flight->toJson()).toJson(QJsonDocument::Indented)));
        m_summary->setHtml(savedBanner(*flight) + formatFlight(*flight, m_amenities));
    m_tabs->setCurrentWidget(m_summary);
    statusBar()->showMessage("Showing saved flight");
}

void MainWindow::refreshSavedList(const QString& selectId)
{
    m_savedList->clear();

    for (const auto& flight : m_store->all()) {
        auto* item = new QListWidgetItem(listLabel(flight), m_savedList);
        item->setData(Qt::UserRole, flight.id);

        if (flight.id == selectId)
            m_savedList->setCurrentItem(item);
    }

    m_removeButton->setEnabled(m_savedList->currentItem() != nullptr);
}