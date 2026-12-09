#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QAbstractSocket>
#include <QByteArray>
#include <QMainWindow>

class QJsonArray;
class QJsonObject;
class QTcpSocket;

namespace Ui {
class ClientWindow;
}

class ClientWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ClientWindow(QWidget *parent = nullptr);
    ~ClientWindow();

private slots:
    void onLoginClicked();
    void onSendClicked();
    void onQuitClicked();
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError error);

private:
    void appendMessage(const QString &text);
    void handleJsonLine(const QByteArray &line);
    void updateUserList(const QJsonArray &users);
    void backToLogin();

    Ui::ClientWindow *ui;
    QTcpSocket *m_socket = nullptr;
    QString m_nickname;
    QByteArray m_readBuffer;
    bool m_manualDisconnect = false;
};

#endif // CLIENTWINDOW_H
