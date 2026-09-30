#pragma once

#include <QMainWindow>
#include <QNetworkAccessManager>

class QDateEdit;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTabWidget;
class QTextBrowser;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    void fetchFlight();

    QLineEdit* m_flightInput;
    QDateEdit* m_dateInput;
    QPushButton* m_fetchButton;
    QTabWidget* m_tabs;
    QTextBrowser* m_summary;
    QPlainTextEdit* m_rawJson;
    QNetworkAccessManager m_network;
};