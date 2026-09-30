#include "ui/MainWindow.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);

    m_fetchButton = new QPushButton("Fetch KL1001", central);
    m_output = new QPlainTextEdit(central);
    m_output->setReadOnly(true);

    layout->addWidget(m_fetchButton);
    layout->addWidget(m_output);

    setCentralWidget(central);
    setWindowTitle("Flight Companion");
    resize(800, 600);

    connect(m_fetchButton, &QPushButton::clicked, this, &MainWindow::fetchFlight);
}

void MainWindow::fetchFlight()
{
    QUrl url("https://api.airfranceklm.com/opendata/flightstatus"
             "?startRange=2026-06-06T00:00:00.000Z"
             "&endRange=2026-06-06T23:59:59.000Z"
             "&carrierCode=KL&flightNumber=1001");

    QNetworkRequest request(url);
    request.setRawHeader("API-Key", qEnvironmentVariable("KLM_API_KEY").toUtf8());
    request.setRawHeader("Accept", "application/hal+json");

    m_output->setPlainText("Loading...");
    QNetworkReply* reply = m_network.get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            m_output->setPlainText("Error: " + reply->errorString());
            return;
        }

        const QByteArray body = reply->readAll();
        const QJsonDocument doc = QJsonDocument::fromJson(body);
        m_output->setPlainText(QString::fromUtf8(doc.toJson(QJsonDocument::Indented)));
        statusBar()->showMessage(QString("Received %1 bytes").arg(body.size()));
    });
}