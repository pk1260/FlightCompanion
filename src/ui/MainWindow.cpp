#include "ui/MainWindow.h"
#include "amenities/AmenitiesProvider.h"
#include "storage/FlightStore.h"
#include "ui/FlightMapWidget.h"

#include <QDateEdit>
#include <QDateTime>
#include <QFontDatabase>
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
#include <QStringList>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {

// ===== Small helpers =====

QString formatClock(const QDateTime& time)
{
    return time.isValid() ? time.toString("HH:mm") : "-";
}

// "PT1H20M" -> "1h 20m"
QString formatDuration(const QString& iso)
{
    static const QRegularExpression re(R"(^PT(?:(\d+)H)?(?:(\d+)M)?)");
    const auto match = re.match(iso);
    if (!match.hasMatch())
        return {};

    const int hours = match.captured(1).toInt();
    const int minutes = match.captured(2).toInt();
    return hours > 0 ? QString("%1h %2m").arg(hours).arg(minutes)
                     : QString("%1m").arg(minutes);
}

QString statusColor(const QString& status)
{
    if (status.contains("CANCEL"))
        return "#d64545";
    if (status.contains("DELAY"))
        return "#e08a1e";
    if (status == "ARRIVED" || status == "ON_TIME" || status == "DEPARTED")
        return "#2e9e5b";
    if (status == "SCHEDULED")
        return "#1f6feb";
    return "#5b6b7f";
}

QString banner(const QString& text, const QString& background, const QString& color)
{
    return QString("<table width='100%' cellpadding='10' bgcolor='%1'>"
                   "<tr><td style='color:%2;'>%3</td></tr></table><br>")
        .arg(background, color, text);
}

QString destinationCode(const Flight& flight)
{
    return flight.legs.isEmpty() ? QString() : flight.legs.last().arrival.airportCode;
}

// ===== Flight tab =====

QString formatStop(const QString& label, const FlightStop& stop, const QString& align)
{
    const auto line = [&](const QString& style, const QString& text) {
        return QString("<p align='%1' style='margin:0; %2'>%3</p>").arg(align, style, text);
    };

    const QString place = stop.city.isEmpty() ? stop.airportName : stop.city;

    QString html;
    html += line("color:#8a94a3; font-size:9pt;", label.toUpper());
    html += line("color:#0b2545; font-size:24pt; font-weight:bold;", stop.airportCode.toHtmlEscaped());
    html += line("color:#5b6b7f;", place.toHtmlEscaped());

    const bool changed = stop.latest.isValid() && stop.latest != stop.scheduled;
    if (changed) {
        html += line("color:#e08a1e; font-size:15pt; font-weight:bold;", formatClock(stop.latest));
        html += line("color:#8a94a3;", "<s>" + formatClock(stop.scheduled) + "</s>");
    } else {
        html += line("color:#0b2545; font-size:15pt; font-weight:bold;", formatClock(stop.scheduled));
    }

    if (stop.scheduled.isValid())
        html += line("color:#8a94a3;", stop.scheduled.toString("ddd d MMM"));

    QStringList extras;
    if (!stop.terminal.isEmpty())
        extras << "Terminal " + stop.terminal.toHtmlEscaped();
    if (!stop.gate.isEmpty())
        extras << "Gate " + stop.gate.toHtmlEscaped();
    if (!extras.isEmpty())
        html += line("color:#0b2545; font-weight:bold;", extras.join(" &middot; "));

    return html;
}

QString formatFlight(const Flight& flight)
{
    QString html = "<table width='100%' cellpadding='16' bgcolor='#ffffff'><tr><td>";

    html += QString("<table width='100%'><tr>"
                    "<td><span style='font-size:18pt; font-weight:bold; color:#0b2545;'>%1%2</span><br>"
                    "<span style='color:#8a94a3;'>%3</span></td>"
                    "<td align='right'><span style='background-color:%4; color:#ffffff; "
                    "font-weight:bold;'>&nbsp;&nbsp;%5&nbsp;&nbsp;</span></td>"
                    "</tr></table>")
                .arg(flight.carrier)
                .arg(flight.number)
                .arg(flight.airlineName.toHtmlEscaped(),
                     statusColor(flight.status),
                     flight.statusText.toUpper().toHtmlEscaped());

    for (const auto& leg : flight.legs) {
        html += QString("<br><table width='100%'><tr>"
                        "<td width='40%' valign='top'>%1</td>"
                        "<td width='20%' valign='middle'>"
                        "<p align='center' style='margin:0; color:#1f6feb; font-size:20pt;'>&#9992;</p>"
                        "<p align='center' style='margin:0; color:#8a94a3;'>%2</p></td>"
                        "<td width='40%' valign='top'>%3</td>"
                        "</tr></table><br>")
                    .arg(formatStop("Departure", leg.departure, "left"),
                         formatDuration(leg.scheduledDuration),
                         formatStop("Arrival", leg.arrival, "right"));

        for (const auto& reason : leg.delayReasons)
            html += banner(reason.toHtmlEscaped(), "#fff4e5", "#8a5300");
    }

    html += "</td></tr></table><br>";
    return html;
}

QString savedBanner(const Flight& flight)
{
    return banner(QString("<b>Saved flight</b> &middot; last updated %1")
                      .arg(flight.fetchedAt.toLocalTime().toString("dd-MM-yyyy HH:mm")),
                  "#e8eef7", "#334e68");
}

QString freshBanner(const Flight& flight)
{
    return banner(QString("<b>Saved flight</b> &middot; still up to date &middot; last updated %1 "
                          "&middot; no request needed")
                      .arg(flight.fetchedAt.toLocalTime().toString("HH:mm")),
                  "#e8eef7", "#334e68");
}

QString offlineBanner(const Flight& flight)
{
    return banner(QString("<b>Offline</b> &middot; showing the saved version &middot; last updated %1")
                      .arg(flight.fetchedAt.toLocalTime().toString("dd-MM-yyyy HH:mm")),
                  "#fff4e5", "#8a5300");
}

// ===== On board tab =====

QString formatOnboard(const FlightLeg& leg, const QString& haul, const AmenitiesProvider* provider)
{
    QString html = "<table width='100%' cellpadding='12' bgcolor='#f4f6f9'><tr><td>";
    html += "<p style='margin:0; color:#8a94a3; font-size:9pt;'>ON BOARD</p>";

    QStringList facts;
    if (!leg.aircraftType.isEmpty())
        facts << leg.aircraftType.toHtmlEscaped();
    facts << (leg.wifiEnabled ? "Wi-Fi available" : "No Wi-Fi");
    html += "<p style='margin:4px 0; color:#0b2545; font-weight:bold;'>"
          + facts.join(" &middot; ") + "</p>";

    if (provider) {
        bool anyAmenities = false;
        for (const QString& cabin : {QStringLiteral("ECONOMY"), QStringLiteral("BUSINESS")}) {
            const auto amenities = provider->amenitiesFor(leg.aircraftTypeCode, haul, cabin);
            if (amenities.isEmpty())
                continue;
            anyAmenities = true;

            QStringList labels;
            for (const auto& amenity : amenities)
                labels << amenity.label.toHtmlEscaped();

            html += QString("<p style='margin:4px 0; color:#0b2545;'><b>%1</b><br>"
                            "<span style='color:#5b6b7f;'>%2</span></p>")
                        .arg(cabin == "ECONOMY" ? "Economy" : "Business",
                             labels.join(" &middot; "));
        }
        if (!anyAmenities)
            html += "<p style='margin:4px 0; color:#5b6b7f;'><i>No on-board information "
                    "for this aircraft type.</i></p>";

        const auto items = provider->entertainmentFor(haul);
        if (items.isEmpty()) {
            html += "<p style='margin:4px 0; color:#5b6b7f;'><i>No seatback entertainment "
                    "on this flight.</i></p>";
        } else {
            QStringList titles;
            for (const auto& item : items)
                titles << item.title.toHtmlEscaped();
            html += "<p style='margin:4px 0; color:#0b2545;'><b>Entertainment</b><br>"
                    "<span style='color:#5b6b7f;'>" + titles.join("<br>") + "</span></p>";
        }

        html += "<p style='margin:6px 0 0 0; color:#8a94a3; font-size:8pt;'>"
                "On-board information is sample data.</p>";
    }

    html += "</td></tr></table>";
    return html;
}

QString formatOnboardPage(const Flight& flight, const AmenitiesProvider* amenities)
{
    QString html = "<table width='100%' cellpadding='16' bgcolor='#ffffff'><tr><td>";
    for (const auto& leg : flight.legs) {
        html += QString("<p style='margin:0 0 8px 0; color:#0b2545; font-size:14pt; "
                        "font-weight:bold;'>%1 &rarr; %2</p>")
                    .arg(leg.departure.airportCode, leg.arrival.airportCode);
        html += formatOnboard(leg, flight.haul, amenities) + "<br>";
    }
    html += "</td></tr></table><br>";
    return html;
}

// ===== Destination tab =====

QString formatWeatherLine(const QString& label, int code, double temperature, const QString& extra)
{
    const WeatherDescription description = describeWeather(code);
    return QString("<tr><td style='color:#8a94a3; padding-right:12px;'>%1</td>"
                   "<td style='font-size:16pt;'>%2</td>"
                   "<td style='color:#0b2545;'>&nbsp;%3 &middot; <b>%4 &deg;C</b>%5</td></tr>")
        .arg(label, description.icon, description.text.toHtmlEscaped(),
             QString::number(qRound(temperature)), extra);
}

QString formatDestination(const Flight& flight, const std::optional<WeatherReport>& weather,
                          WeatherService::Source source, const QString& status)
{
    if (flight.legs.isEmpty())
        return {};

    const FlightStop& arrival = flight.legs.last().arrival;
    const QString place = arrival.city.isEmpty() ? arrival.airportName : arrival.city;
    const QDateTime arrivalTime = arrival.latest.isValid() ? arrival.latest : arrival.scheduled;

    QString html = "<table width='100%' cellpadding='16' bgcolor='#ffffff'><tr><td>";
    html += "<p style='margin:0; color:#8a94a3; font-size:9pt;'>DESTINATION</p>";
    html += QString("<p style='margin:0; color:#0b2545; font-size:22pt; font-weight:bold;'>%1</p>")
                .arg(place.toHtmlEscaped());
    html += QString("<p style='margin:0; color:#5b6b7f;'>%1 (%2)</p>")
                .arg(arrival.airportName.toHtmlEscaped(), arrival.airportCode.toHtmlEscaped());
    if (arrivalTime.isValid())
        html += QString("<p style='margin:12px 0 0 0; color:#0b2545;'>"
                        "Arrival: <b>%1</b> local time</p>")
                    .arg(arrivalTime.toString("ddd d MMM, HH:mm"));
    html += "<br>";

    if (!weather) {
        html += QString("<p style='margin:0; color:#8a94a3;'><i>%1</i></p>")
                    .arg(status.toHtmlEscaped());
        html += "</td></tr></table><br>";
        return html;
    }

    // At arrival and right now
    html += "<p style='margin:0 0 4px 0; color:#8a94a3; font-size:9pt;'>WEATHER</p><table>";
    if (arrivalTime.isValid()) {
        if (const auto hour = weather->hourAt(arrivalTime)) {
            html += formatWeatherLine(QString("At arrival (%1)").arg(hour->time.toString("HH:mm")),
                                      hour->weatherCode, hour->temperature,
                                      QString(" &middot; %1% chance of rain")
                                          .arg(hour->precipitationProbability));
        }
    }
    html += formatWeatherLine("Right now", weather->weatherCode, weather->temperature,
                              QString(" &middot; wind %1 km/h").arg(qRound(weather->windSpeed)));
    html += "</table>";

    // Daylight on the day you land
    if (arrivalTime.isValid()) {
        if (const auto day = weather->dayOf(arrivalTime.date())) {
            const bool dark = arrivalTime < day->sunrise || arrivalTime > day->sunset;
            html += QString("<p style='margin:8px 0 0 0; color:#5b6b7f;'>%1 &middot; "
                            "sunrise %2, sunset %3</p>")
                        .arg(dark ? "You land in the dark" : "You land in daylight",
                             day->sunrise.toString("HH:mm"), day->sunset.toString("HH:mm"));
        }
    }

    // The next days
    html += "<table style='margin-top:8px;'>";
    for (const auto& day : weather->daily) {
        const WeatherDescription description = describeWeather(day.weatherCode);
        html += QString("<tr><td style='color:#5b6b7f; padding-right:12px;'>%1</td><td>%2</td>"
                        "<td style='color:#0b2545;'>&nbsp;%3&deg; / <b>%4&deg;</b></td></tr>")
                    .arg(day.date.toString("ddd d MMM"), description.icon,
                         QString::number(qRound(day.minTemperature)),
                         QString::number(qRound(day.maxTemperature)));
    }
    html += "</table>";

    // Where the weather came from
    QString origin;
    switch (source) {
    case WeatherService::Source::Network:
        origin = "Updated just now";
        break;
    case WeatherService::Source::Fresh:
        origin = QString("Saved weather from %1, still up to date")
                     .arg(weather->fetchedAt.toLocalTime().toString("HH:mm"));
        break;
    case WeatherService::Source::Cache:
        origin = QString("<b>Offline</b> &middot; weather from %1")
                     .arg(weather->fetchedAt.toLocalTime().toString("dd-MM HH:mm"));
        break;
    }
    html += QString("<p style='margin:10px 0 0 0; color:#8a94a3; font-size:8pt;'>"
                    "%1 &middot; Weather data by Open-Meteo.com</p>")
                .arg(origin);

    html += "</td></tr></table><br>";
    return html;
}

// ===== Saved flights list =====

QString listLabel(const Flight& flight)
{
    QString route;
    if (!flight.legs.isEmpty())
        route = flight.legs.first().departure.airportCode + "  \u2192  "
              + flight.legs.last().arrival.airportCode;

    return QString("%1%2   %3\n%4")
        .arg(flight.carrier)
        .arg(flight.number)
        .arg(route, flight.scheduleDate.toString("d MMM yyyy"));
}

} // namespace

// ===== Building the window =====

MainWindow::MainWindow(FlightService* service, FlightStore* store,
                       const AmenitiesProvider* amenities, WeatherService* weather, QWidget* parent)
    : QMainWindow(parent), m_service(service), m_store(store), m_amenities(amenities),
      m_weather(weather)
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
    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::onRefreshClicked);
    connect(m_service, &FlightService::flightsReady, this, &MainWindow::onFlightsReady);
    connect(m_service, &FlightService::searchFailed, this, &MainWindow::onSearchFailed);
    connect(m_service, &FlightService::statsChanged, this, &MainWindow::onStatsChanged);

    // Saved flights
    connect(m_saveButton, &QPushButton::clicked, this, &MainWindow::onSaveClicked);
    connect(m_removeButton, &QPushButton::clicked, this, &MainWindow::onRemoveClicked);
    connect(m_savedList, &QListWidget::itemClicked, this, &MainWindow::onSavedFlightClicked);
    connect(m_savedList, &QListWidget::itemSelectionChanged, this, [this] {
        m_removeButton->setEnabled(m_savedList->currentItem() != nullptr);
    });
    connect(m_service, &FlightService::savedFlightsChanged, this, [this] {
        const auto* item = m_savedList->currentItem();
        refreshSavedList(item ? item->data(Qt::UserRole).toString() : QString());
    });

    // Weather
    connect(m_weather, &WeatherService::weatherReady, this, &MainWindow::onWeatherReady);
    connect(m_weather, &WeatherService::weatherFailed, this, &MainWindow::onWeatherFailed);

    refreshSavedList();

    m_statsLabel = new QLabel(this);
    statusBar()->addPermanentWidget(m_statsLabel);
    onStatsChanged(m_service->stats());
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

    // Search row
    auto* searchRow = new QHBoxLayout;

    m_flightInput = new QLineEdit(area);
    m_flightInput->setPlaceholderText("Flight number, e.g. KL1001");

    m_dateInput = new QDateEdit(QDate::currentDate(), area);
    m_dateInput->setCalendarPopup(true);
    m_dateInput->setDisplayFormat("dd-MM-yyyy");

    m_fetchButton = new QPushButton("Search", area);

    searchRow->addWidget(m_flightInput);
    searchRow->addWidget(m_dateInput);
    searchRow->addWidget(m_fetchButton);

    // Tabs
    m_summary = new QTextBrowser(area);
    m_map = new FlightMapWidget(area);
    m_onboard = new QTextBrowser(area);
    m_destination = new QTextBrowser(area);

    m_tabs = new QTabWidget(area);
    m_tabs->addTab(m_summary, "Flight");
    m_tabs->addTab(m_map, "Map");
    m_tabs->addTab(m_onboard, "On board");
    m_tabs->addTab(m_destination, "Destination");

#ifndef NDEBUG
    // Raw API response, only for developers
    m_rawJson = new QPlainTextEdit(area);
    m_rawJson->setReadOnly(true);
    m_rawJson->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_tabs->addTab(m_rawJson, "Raw JSON");
#endif

    // Buttons
    m_saveButton = new QPushButton("Save flight", area);
    m_saveButton->setEnabled(false);

    m_refreshButton = new QPushButton("Refresh", area);
    m_refreshButton->setEnabled(false);

    auto* buttonRow = new QHBoxLayout;
    buttonRow->addWidget(m_saveButton);
    buttonRow->addWidget(m_refreshButton);

    layout->addLayout(searchRow);
    layout->addWidget(m_tabs);
    layout->addLayout(buttonRow);

    return area;
}

// ===== Searching =====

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
    m_tabs->setCurrentWidget(m_summary);   // a new search: show the flight tab

    m_service->search(carrier, number, date);
}

void MainWindow::onFlightsReady(const QList<Flight>& flights, const QByteArray& rawJson,
                                FlightService::Source source)
{
    m_fetchButton->setEnabled(true);
    m_currentFlights = flights;
    m_saveButton->setEnabled(!flights.isEmpty() && source == FlightService::Source::Network);

    if (m_rawJson) {
        if (source == FlightService::Source::Network) {
            const auto doc = QJsonDocument::fromJson(rawJson);
            m_rawJson->setPlainText(QString::fromUtf8(doc.toJson(QJsonDocument::Indented)));
        } else {
            m_rawJson->setPlainText("No request was made: this flight comes from local storage.");
        }
    }

    Banner banner = Banner::None;
    if (source == FlightService::Source::Fresh)
        banner = Banner::Fresh;
    else if (source == FlightService::Source::Cache)
        banner = Banner::Offline;

    showFlights(flights, banner);

    switch (source) {
    case FlightService::Source::Network:
        statusBar()->showMessage(QString("Received %1 bytes from KLM").arg(rawJson.size()), 5000);
        break;
    case FlightService::Source::Fresh:
        statusBar()->showMessage("Saved version is still up to date: no request needed", 5000);
        break;
    case FlightService::Source::Cache:
        statusBar()->showMessage("Showing saved data", 5000);
        break;
    }
}

void MainWindow::onSearchFailed(const QString& message)
{
    m_fetchButton->setEnabled(true);
    m_currentFlights.clear();
    m_saveButton->setEnabled(false);
    clearFlights(message);
}

void MainWindow::onRefreshClicked()
{
    if (!m_shownFlight)
        return;

    m_refreshButton->setEnabled(false);
    statusBar()->showMessage("Refreshing...");
    m_service->refresh(*m_shownFlight);
}

void MainWindow::onStatsChanged(const SyncStats& stats)
{
    m_statsLabel->setText(QString("Requests today: %1 / %2  ·  saved by cache: %3")
                              .arg(stats.requestsToday)
                              .arg(stats.dailyLimit)
                              .arg(stats.cacheHits));
}

// ===== Saved flights =====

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
    statusBar()->showMessage(QString("Saved %1 flight(s)").arg(m_currentFlights.size()), 5000);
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
    clearFlights({});
    if (m_rawJson)
        m_rawJson->clear();
    statusBar()->showMessage("Flight removed", 5000);
}

void MainWindow::onSavedFlightClicked(QListWidgetItem* item)
{
    const QString id = item->data(Qt::UserRole).toString();
    const auto flight = m_store->load(id);
    if (!flight) {
        clearFlights("This flight could not be loaded.");
        return;
    }

    // Show the saved version straight away...
    m_currentFlights.clear();
    m_saveButton->setEnabled(false);
    showFlights({*flight}, Banner::Saved);

    if (m_rawJson)
        m_rawJson->setPlainText(
            QString::fromUtf8(QJsonDocument(flight->toJson()).toJson(QJsonDocument::Indented)));

    // ...and let the strategy decide whether it needs updating
    m_service->search(flight->carrier, flight->number, flight->scheduleDate);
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

// ===== Weather =====

void MainWindow::onWeatherReady(const WeatherReport& report, WeatherService::Source source)
{
    if (!m_shownFlight || destinationCode(*m_shownFlight) != report.locationKey)
        return;   // weather for a flight that is no longer on screen

    m_weatherReport = report;
    m_weatherSource = source;
    renderDestination();
}

void MainWindow::onWeatherFailed(const QString& locationKey, const QString& message)
{
    if (!m_shownFlight || destinationCode(*m_shownFlight) != locationKey)
        return;

    m_weatherReport.reset();
    m_weatherStatus = message;
    renderDestination();
}

// ===== Filling the tabs =====

void MainWindow::showFlights(const QList<Flight>& flights, Banner banner)
{
    if (flights.isEmpty()) {
        clearFlights("No flight found for this number and date.");
        return;
    }

    const auto bannerFor = [banner](const Flight& flight) -> QString {
        switch (banner) {
        case Banner::Saved:   return savedBanner(flight);
        case Banner::Fresh:   return freshBanner(flight);
        case Banner::Offline: return offlineBanner(flight);
        case Banner::None:    break;
        }
        return {};
    };

    QString flightHtml;
    QString onboardHtml;
    for (const auto& flight : flights) {
        flightHtml += bannerFor(flight) + formatFlight(flight);
        onboardHtml += formatOnboardPage(flight, m_amenities);
    }

    m_summary->setHtml(flightHtml);
    m_onboard->setHtml(onboardHtml);
    m_map->setFlight(flights.first());

    m_shownFlight = flights.first();
    m_refreshButton->setEnabled(true);

    // Destination: keep the weather if it is still the same place, otherwise wait for new weather
    const QString code = destinationCode(flights.first());
    if (!m_weatherReport || m_weatherReport->locationKey != code) {
        m_weatherReport.reset();
        m_weatherStatus = tr("Loading the weather...");
    }
    renderDestination();

    if (!flights.first().legs.isEmpty())
        m_weather->weatherFor(flights.first().legs.last().arrival);
}

void MainWindow::clearFlights(const QString& message)
{
    m_summary->setPlainText(message);
    m_onboard->clear();
    m_destination->clear();
    m_map->clear();

    m_shownFlight.reset();
    m_weatherReport.reset();
    m_refreshButton->setEnabled(false);
}

void MainWindow::renderDestination()
{
    if (!m_shownFlight) {
        m_destination->clear();
        return;
    }
    m_destination->setHtml(
        formatDestination(*m_shownFlight, m_weatherReport, m_weatherSource, m_weatherStatus));
}