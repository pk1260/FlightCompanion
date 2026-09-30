#include "ui/MainWindow.h"

#include <QDateEdit>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QNetworkReply>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QStatusBar>
#include <QTabWidget>
#include <QTextBrowser>
#include <QUrlQuery>
#include <QVBoxLayout>

namespace {
QString formatTime(const QJsonValue& value)
{
    const auto time = QDateTime::fromString(value.toString(), Qt::ISODateWithMs);
    return time.isValid() ? time.toString("dd-MM HH:mm") : "-";
}

QString formatStop(const QString& title, const QJsonObject& info)
{
    const auto airport = info["airport"].toObject();
    const auto times = info["times"].toObject();
    const auto places = airport["places"].toObject();

    QString html = QString("<h3>%1: %2 (%3)</h3>")
                       .arg(title,
                            airport["nameLangTranl"].toString().toHtmlEscaped(),
                            airport["code"].toString());

    html += QString("Scheduled: %1<br>").arg(formatTime(times["scheduled"]));

    if (times.contains("latestPublished"))
        html += QString("Latest: <b>%1</b><br>").arg(formatTime(times["latestPublished"]));

    const auto gates = places["gateNumber"].toArray();
    if (!gates.isEmpty())
        html += QString("Gate: %1<br>").arg(gates.first().toString());

    if (places.contains("terminalCode"))
        html += QString("Terminal: %1<br>").arg(places["terminalCode"].toString());

    return html;
}

QString formatFlight(const QJsonObject& flight)
{
    const QString carrier = flight["airline"].toObject()["code"].toString();
    const int number = flight["flightNumber"].toInt();
    const QString status = flight["flightStatusPublicLangTransl"].toString();

    QString html = QString("<h2>%1%2 &mdash; %3</h2>")
                       .arg(carrier)
                       .arg(number)
                       .arg(status.toHtmlEscaped());

    for (const auto& legValue : flight["flightLegs"].toArray()) {
        const auto leg = legValue.toObject();

        html += formatStop("Departure", leg["departureInformation"].toObject());
        html += formatStop("Arrival", leg["arrivalInformation"].toObject());

        const QString aircraft = leg["aircraft"].toObject()["typeName"].toString();
        if (!aircraft.isEmpty())
            html += QString("<p>Aircraft: %1</p>").arg(aircraft.toHtmlEscaped());

        const auto delays = leg["irregularity"].toObject()["delayReasonPublicLangTransl"].toArray();
        for (const auto& reason : delays)
            html += QString("<p><i>%1</i></p>").arg(reason.toString().toHtmlEscaped());
    }
    return html;
}

}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    auto* searchRow = new QHBoxLayout;

    m_flightInput = new QLineEdit(central);
    m_flightInput->setPlaceholderText("Flight number, e.g. KL1001");

    m_dateInput = new QDateEdit(QDate::currentDate(), central);
    m_dateInput->setCalendarPopup(true);
    m_dateInput->setDisplayFormat("dd-MM-yyyy");

    m_fetchButton = new QPushButton("Search", central);

    m_summary = new QTextBrowser(central);
    m_rawJson = new QPlainTextEdit(central);
    m_rawJson->setReadOnly(true);

    m_tabs = new QTabWidget(central);
    m_tabs->addTab(m_summary, "Flight");
    m_tabs->addTab(m_rawJson, "Raw JSON");

    searchRow->addWidget(m_flightInput);
    searchRow->addWidget(m_dateInput);
    searchRow->addWidget(m_fetchButton);

    layout->addLayout(searchRow);
    layout->addWidget(m_tabs);

    setCentralWidget(central);
    setWindowTitle("Flight Companion");
    resize(800, 600);

    connect(m_fetchButton, &QPushButton::clicked, this, &MainWindow::fetchFlight);
    connect(m_flightInput, &QLineEdit::returnPressed, this, &MainWindow::fetchFlight);
}

void MainWindow::fetchFlight()
{
    const QString apiKey = qEnvironmentVariable("KLM_API_KEY");
    if (apiKey.isEmpty()) {
        m_summary->setPlainText("Error: KLM_API_KEY is not set.");
        return;
    }

    static const QRegularExpression pattern(R"(^\s*([A-Za-z0-9]{2})\s*(\d{1,4})\s*$)");
    const auto match = pattern.match(m_flightInput->text());
    if (!match.hasMatch()) {
        m_summary->setPlainText("Please enter a valid flight number, for example KL1001.");
        return;
    }
    const QString carrier = match.captured(1).toUpper();
    const QString number = match.captured(2);

    const QString day = m_dateInput->date().toString(Qt::ISODate);

    QUrlQuery query;
    query.addQueryItem("startRange", day + "T00:00:00.000Z");
    query.addQueryItem("endRange", day + "T23:59:59.000Z");
    query.addQueryItem("carrierCode", carrier);
    query.addQueryItem("flightNumber", number);

    QUrl url("https://api.airfranceklm.com/opendata/flightstatus");
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setRawHeader("API-Key", apiKey.toUtf8());
    request.setRawHeader("Accept", "application/hal+json");

    // 4. Send the request
    m_summary->setPlainText(QString("Searching %1%2 on %3...").arg(carrier, number, day));
    m_fetchButton->setEnabled(false);
    QNetworkReply* reply = m_network.get(request);

    // 5. Handle the response
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        m_fetchButton->setEnabled(true);

        if (reply->error() != QNetworkReply::NoError) {
            m_summary->setPlainText("Error: " + reply->errorString());
            return;
        }

        const QByteArray body = reply->readAll();
        const QJsonDocument doc = QJsonDocument::fromJson(body);
        m_rawJson->setPlainText(QString::fromUtf8(doc.toJson(QJsonDocument::Indented)));

        const auto flights = doc.object()["operationalFlights"].toArray();
        if (flights.isEmpty()) {
            m_summary->setPlainText("No flight found for this number and date.");
        } else {
            QString html;
            for (const auto& flight : flights)
                html += formatFlight(flight.toObject()) + "<hr>";
            m_summary->setHtml(html);
        }

        m_tabs->setCurrentWidget(m_summary);
        statusBar()->showMessage(QString("Received %1 bytes, last updated %2")
                                     .arg(body.size())
                                     .arg(QTime::currentTime().toString("HH:mm:ss")));
    });
}