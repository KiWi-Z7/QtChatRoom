#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QHash>
#include <QMainWindow>

class QTcpServer;
class QTcpSocket;

namespace Ui {
class ServerWindow;
}

class ServerWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow();

private slots:
    void onStartStopClicked();
    void onNewConnection();
    void onClientReadyRead();
    void onClientDisconnected();

private:
    void appendLog(const QString &text);
    void startServer();
    void stopServer();
    void broadcastRaw(const QByteArray &data);
    QString clientLabel(QTcpSocket *socket) const;

    Ui::ServerWindow *ui;
    QTcpServer *m_server = nullptr;
    QHash<QTcpSocket *, QString> m_clients;
    bool m_running = false;
};

#endif // SERVERWINDOW_H
