#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QByteArray>
#include <QHash>
#include <QMainWindow>
#include <QStringList>

class QJsonObject;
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
    void handleJsonLine(QTcpSocket *socket, const QByteArray &line);
    void handleLogin(QTcpSocket *socket, const QJsonObject &object);
    void handleMessage(QTcpSocket *socket, const QJsonObject &object);
    void handlePrivate(QTcpSocket *socket, const QJsonObject &object);
    void broadcastJson(const QJsonObject &object);
    void sendJsonTo(QTcpSocket *socket, const QJsonObject &object);
    void sendUserList();
    QStringList onlineUsers() const;
    QString clientAddress(QTcpSocket *socket) const;
    QString clientLabel(QTcpSocket *socket) const;

    Ui::ServerWindow *ui;
    QTcpServer *m_server = nullptr;
    QHash<QTcpSocket *, QString> m_clients;   // 连接 -> 昵称
    QHash<QTcpSocket *, QByteArray> m_buffers; // 每个连接的行缓冲
    bool m_running = false;
};

#endif // SERVERWINDOW_H
