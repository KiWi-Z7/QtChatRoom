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
    void onUserClicked();
    void onUserDoubleClicked();

private:
    void appendMessage(const QString &text);
    void handleJsonLine(const QByteArray &line);
    void updateUserList(const QJsonArray &users);
    void backToLogin();
    void updateStatusMessage();

    Ui::ClientWindow *ui;
    QTcpSocket *m_socket = nullptr;
    QString m_nickname;
    QByteArray m_readBuffer;
    bool m_manualDisconnect = false;
    QString m_currentPrivateTarget;   // 空串表示公聊，非空表示私聊目标
};

#endif // CLIENTWINDOW_H
