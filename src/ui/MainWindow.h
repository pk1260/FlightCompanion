#pragma once

#include <QMainWindow>
#include <QNetworkAccessManager>

class QPushButton;
class QPlainTextEdit;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    void fetchFlight();

    QPushButton* m_fetchButton;
    QPlainTextEdit* m_output;
    QNetworkAccessManager m_network;
};