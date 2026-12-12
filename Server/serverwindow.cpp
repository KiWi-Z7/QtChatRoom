#include "serverwindow.h"
#include "ui_serverwindow.h"

#include "clienttask.h"

#include <QCoreApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QMessageBox>
#include <QTcpServer>
#include <QThread>
#include <QThreadPool>
#include <QTime>

// 重写 incomingConnection，把新连接的套接字描述符直接交给线程池处理，
// 主线程只做 UI 和全局状态维护。
class ChatServer : public QTcpServer
{
public:
    explicit ChatServer(ServerWindow *window, QObject *parent = nullptr)
        : QTcpServer(parent)
        , m_window(window)
    {
    }

protected:
    void incomingConnection(qintptr socketDescriptor) override
    {
        m_window->registerTask(socketDescriptor);
    }

private:
    ServerWindow *m_window;
};

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ServerWindow)
{
    ui->setupUi(this);

    m_server = new ChatServer(this, this);
    connect(ui->btnStartStop, &QPushButton::clicked,
            this, &ServerWindow::onStartStopClicked);

    QThreadPool::globalInstance()->setMaxThreadCount(8);

    appendLog(QStringLiteral("服务器程序已启动，等待开始监听。"));
    appendLog(QStringLiteral("线程池就绪，最大工作线程数：%1。")
                  .arg(QThreadPool::globalInstance()->maxThreadCount()));
    ui->statusbar->showMessage(QStringLiteral("赵琦  2024414290141"));
}

ServerWindow::~ServerWindow()
{
    if (m_server->isListening())
        m_server->close();

    const QList<ClientTask *> tasks = m_tasks.keys();
    for (ClientTask *task : tasks)
        task->stop();
    m_tasks.clear();

    // 等待工作线程退出；期间继续处理事件，避免工作线程的阻塞调用死锁
    QElapsedTimer timer;
    timer.start();
    while (QThreadPool::globalInstance()->activeThreadCount() > 0 && timer.elapsed() < 3000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
        QThread::msleep(10);
    }

    delete ui;
}

void ServerWindow::appendLog(const QString &text)
{
    const QString line = QStringLiteral("[%1] %2")
                             .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), text);
    ui->textEditLog->append(line);
    qDebug().noquote() << line;
}

void ServerWindow::logText(const QString &text)
{
    appendLog(text);
}

void ServerWindow::onStartStopClicked()
{
    if (!m_running)
        startServer();
    else
        stopServer();
}

void ServerWindow::startServer()
{
    const quint16 port = quint16(ui->spinBoxPort->value());
    // 只监听 IPv4，日志里的对端地址可直接显示为 127.0.0.1:端口
    if (!m_server->listen(QHostAddress::AnyIPv4, port)) {
        appendLog(QStringLiteral("服务器启动失败：%1").arg(m_server->errorString()));
        QMessageBox::critical(this, QStringLiteral("启动失败"),
                              QStringLiteral("无法监听端口 %1：\n%2")
                                  .arg(port).arg(m_server->errorString()));
        return;
    }

    m_running = true;
    ui->btnStartStop->setText(QStringLiteral("停止服务器"));
    ui->spinBoxPort->setEnabled(false);
    ui->lblStatus->setText(QStringLiteral("监听中：端口 %1").arg(port));
    ui->lblStatus->setStyleSheet(QStringLiteral("color:#67c23a;"));
    appendLog(QStringLiteral("服务器已启动，监听端口 %1，等待客户端连接。").arg(port));
}

void ServerWindow::stopServer()
{
    m_server->close();

    const QList<ClientTask *> tasks = m_tasks.keys();
    for (ClientTask *task : tasks) {
        const QString addr = task->address();
        appendLog(QStringLiteral("关闭连接：%1")
                      .arg(addr.isEmpty() ? QStringLiteral("（排队中，尚未建立）") : addr));
        task->stop();
    }
    m_tasks.clear();

    m_running = false;
    ui->btnStartStop->setText(QStringLiteral("启动服务器"));
    ui->spinBoxPort->setEnabled(true);
    ui->lblStatus->setText(QStringLiteral("未启动"));
    ui->lblStatus->setStyleSheet(QStringLiteral("color:#909399;"));
    appendLog(QStringLiteral("服务器已停止。"));
}

void ServerWindow::registerTask(qintptr socketDescriptor)
{
    ClientTask *task = new ClientTask(socketDescriptor, this);
    m_tasks.insert(task, QString());

    appendLog(QStringLiteral("收到新连接（描述符 %1），当前连接数 %2，活动线程数 %3。")
                  .arg(QString::number(socketDescriptor))
                  .arg(m_tasks.size())
                  .arg(QThreadPool::globalInstance()->activeThreadCount()));

    QThreadPool::globalInstance()->start(task);
}

QString ServerWindow::handleTaskLogin(ClientTask *task, const QString &username)
{
    if (username.isEmpty()) {
        appendLog(QStringLiteral("登录失败：昵称为空（%1）。").arg(task->address()));
        return QStringLiteral("昵称不能为空。");
    }

    const QString oldName = m_tasks.value(task);
    if (!oldName.isEmpty())
        return QStringLiteral("当前连接已登录，昵称为“%1”。").arg(oldName);

    // 昵称唯一，避免多客户端用户列表出现重名
    for (auto it = m_tasks.constBegin(); it != m_tasks.constEnd(); ++it) {
        if (it.key() != task && it.value() == username) {
            appendLog(QStringLiteral("登录被拒绝：昵称“%1”已被占用（%2）。")
                          .arg(username, task->address()));
            return QStringLiteral("昵称“%1”已被使用，请更换昵称。").arg(username);
        }
    }

    m_tasks[task] = username;
    appendLog(QStringLiteral("用户登录：%1（%2，线程 %3）。")
                  .arg(username, task->address(),
                       QString::number(quintptr(QThread::currentThreadId()), 16)));

    QJsonObject newUser;
    newUser.insert(QStringLiteral("type"), QStringLiteral("newuser"));
    newUser.insert(QStringLiteral("username"), username);
    broadcastJson(newUser);

    sendUserList();
    return QString();
}

void ServerWindow::handleTaskMessage(ClientTask *task, const QString &text)
{
    const QString sender = m_tasks.value(task);
    if (sender.isEmpty()) {
        appendLog(QStringLiteral("未登录连接尝试发消息，已忽略（%1）。").arg(task->address()));
        return;
    }

    if (text.isEmpty()) {
        appendLog(QStringLiteral("收到空消息，已忽略（%1）。").arg(sender));
        return;
    }

    QJsonObject message;
    message.insert(QStringLiteral("type"), QStringLiteral("message"));
    message.insert(QStringLiteral("sender"), sender);
    message.insert(QStringLiteral("text"), text);

    appendLog(QStringLiteral("广播消息：%1：%2").arg(sender, text));
    broadcastJson(message);
}

void ServerWindow::handleTaskPrivate(ClientTask *task, const QString &target, const QString &text)
{
    const QString sender = m_tasks.value(task);
    if (sender.isEmpty()) {
        appendLog(QStringLiteral("未登录连接尝试发私聊，已拒绝（%1）。").arg(task->address()));
        return;
    }

    if (target.isEmpty() || text.isEmpty()) {
        appendLog(QStringLiteral("收到非法私聊请求（%1）。").arg(sender));
        return;
    }

    ClientTask *targetTask = nullptr;
    for (auto it = m_tasks.constBegin(); it != m_tasks.constEnd(); ++it) {
        if (it.value() == target && it.key() != task) {
            targetTask = it.key();
            break;
        }
    }

    if (!targetTask) {
        QJsonObject notice;
        notice.insert(QStringLiteral("type"), QStringLiteral("notice"));
        notice.insert(QStringLiteral("text"),
                      QStringLiteral("用户“%1”当前不在线。").arg(target));
        sendJsonTo(task, notice);
        appendLog(QStringLiteral("私聊失败：%1 -> %2（目标不在线）。").arg(sender, target));
        return;
    }

    QJsonObject privateMsg;
    privateMsg.insert(QStringLiteral("type"), QStringLiteral("private"));
    privateMsg.insert(QStringLiteral("sender"), sender);
    privateMsg.insert(QStringLiteral("target"), target);
    privateMsg.insert(QStringLiteral("text"), text);

    // 转发给目标，并回显给发送者
    sendJsonTo(targetTask, privateMsg);
    sendJsonTo(task, privateMsg);

    appendLog(QStringLiteral("私聊：%1 -> %2：%3").arg(sender, target, text));
}

void ServerWindow::handleTaskClosed(ClientTask *task)
{
    if (!m_tasks.contains(task))
        return;

    const QString username = m_tasks.value(task);
    m_tasks.remove(task);

    appendLog(QStringLiteral("客户端断开：%1，当前连接数 %2。")
                  .arg(task->address())
                  .arg(m_tasks.size()));

    if (!username.isEmpty()) {
        QJsonObject leftUser;
        leftUser.insert(QStringLiteral("type"), QStringLiteral("leftuser"));
        leftUser.insert(QStringLiteral("username"), username);
        broadcastJson(leftUser);

        // 断开后立即重发在线列表，保证其余客户端的列表一致
        sendUserList();
    }
}

void ServerWindow::broadcastJson(const QJsonObject &object)
{
    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Compact);

    for (auto it = m_tasks.constBegin(); it != m_tasks.constEnd(); ++it)
        it.key()->enqueueJson(data);
}

void ServerWindow::sendJsonTo(ClientTask *task, const QJsonObject &object)
{
    task->enqueueJson(QJsonDocument(object).toJson(QJsonDocument::Compact));
}

void ServerWindow::sendUserList()
{
    QJsonArray users;
    const QStringList names = onlineUsers();
    for (const QString &name : names)
        users.append(name);

    QJsonObject object;
    object.insert(QStringLiteral("type"), QStringLiteral("userlist"));
    object.insert(QStringLiteral("userlist"), users);
    broadcastJson(object);

    appendLog(QStringLiteral("广播用户列表：%1").arg(names.join(QStringLiteral(", "))));
}

QStringList ServerWindow::onlineUsers() const
{
    QStringList users;
    for (auto it = m_tasks.constBegin(); it != m_tasks.constEnd(); ++it) {
        if (!it.value().isEmpty())
            users.append(it.value());
    }
    users.sort();
    return users;
}
