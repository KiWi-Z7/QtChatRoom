#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QHash>
#include <QMainWindow>
#include <QStringList>

class ClientTask;
class QJsonObject;
class QTcpServer;

namespace Ui {
class ServerWindow;
}

class ServerWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow();

    // 由 ChatServer 在收到新连接时调用（主线程）
    void registerTask(qintptr socketDescriptor);
    // 供工作线程写日志（通过队列连接回到主线程执行）
    void logText(const QString &text);

    // 以下方法只允许主线程调用，工作线程通过 BlockingQueuedConnection 请求
    QString handleTaskLogin(ClientTask *task, const QString &username);
    void handleTaskMessage(ClientTask *task, const QString &text);
    void handleTaskPrivate(ClientTask *task, const QString &target, const QString &text);
    void handleTaskClosed(ClientTask *task);

private slots:
    void onStartStopClicked();

private:
    void appendLog(const QString &text);
    void startServer();
    void stopServer();
    void broadcastJson(const QJsonObject &object);
    void sendJsonTo(ClientTask *task, const QJsonObject &object);
    void sendUserList();
    QStringList onlineUsers() const;

    Ui::ServerWindow *ui;
    QTcpServer *m_server = nullptr;
    QHash<ClientTask *, QString> m_tasks;   // 连接任务 -> 昵称
    bool m_running = false;
};

#endif // SERVERWINDOW_H
