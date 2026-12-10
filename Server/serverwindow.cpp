#include "serverwindow.h"
#include "ui_serverwindow.h"

#include <QDebug>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QMessageBox>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTime>

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ServerWindow)
{
    ui->setupUi(this);

    m_server = new QTcpServer(this);
    connect(m_server, &QTcpServer::newConnection,
            this, &ServerWindow::onNewConnection);
    connect(ui->btnStartStop, &QPushButton::clicked,
            this, &ServerWindow::onStartStopClicked);

    appendLog(QStringLiteral("服务器程序已启动，等待开始监听。"));
    ui->statusbar->showMessage(QStringLiteral("赵琦  2024414290141"));
}

ServerWindow::~ServerWindow()
{
    if (m_server->isListening())
        m_server->close();

    const QList<QTcpSocket *> sockets = m_clients.keys();
    for (QTcpSocket *socket : sockets) {
        socket->disconnect(this);
        socket->abort();
        socket->deleteLater();
    }
    m_clients.clear();
    m_buffers.clear();

    delete ui;
}

void ServerWindow::appendLog(const QString &text)
{
    const QString line = QStringLiteral("[%1] %2")
                             .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), text);
    ui->textEditLog->append(line);
    qDebug().noquote() << line;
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
    if (!m_server->listen(QHostAddress::Any, port)) {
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

    const QList<QTcpSocket *> sockets = m_clients.keys();
    for (QTcpSocket *socket : sockets) {
        appendLog(QStringLiteral("关闭连接：%1").arg(clientLabel(socket)));
        socket->disconnect(this);
        socket->abort();
        socket->deleteLater();
    }
    m_clients.clear();
    m_buffers.clear();

    m_running = false;
    ui->btnStartStop->setText(QStringLiteral("启动服务器"));
    ui->spinBoxPort->setEnabled(true);
    ui->lblStatus->setText(QStringLiteral("未启动"));
    ui->lblStatus->setStyleSheet(QStringLiteral("color:#909399;"));
    appendLog(QStringLiteral("服务器已停止。"));
}

void ServerWindow::onNewConnection()
{
    while (QTcpSocket *socket = m_server->nextPendingConnection()) {
        m_clients.insert(socket, QString());
        m_buffers.insert(socket, QByteArray());

        connect(socket, &QTcpSocket::readyRead,
                this, &ServerWindow::onClientReadyRead);
        connect(socket, &QTcpSocket::disconnected,
                this, &ServerWindow::onClientDisconnected);

        appendLog(QStringLiteral("客户端已连接：%1，当前连接数 %2。")
                      .arg(clientAddress(socket)).arg(m_clients.size()));
    }
}

void ServerWindow::onClientReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    QByteArray &buffer = m_buffers[socket];
    buffer.append(socket->readAll());

    int index = buffer.indexOf('\n');
    while (index >= 0) {
        QByteArray line = buffer.left(index);
        buffer.remove(0, index + 1);
        if (line.endsWith('\r'))
            line.chop(1);

        if (!line.trimmed().isEmpty())
            handleJsonLine(socket, line);

        index = buffer.indexOf('\n');
    }
}

void ServerWindow::handleJsonLine(QTcpSocket *socket, const QByteArray &line)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        appendLog(QStringLiteral("JSON 解析失败（%1）：%2")
                      .arg(clientLabel(socket), parseError.errorString()));
        return;
    }

    if (!document.isObject()) {
        appendLog(QStringLiteral("收到非 JSON 对象（%1），已忽略。")
                      .arg(clientLabel(socket)));
        return;
    }

    const QJsonObject object = document.object();
    const QString type = object.value(QStringLiteral("type")).toString();

    appendLog(QStringLiteral("收到来自 %1 的 JSON：\n%2")
                  .arg(clientLabel(socket),
                       QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Indented))));

    if (type == QStringLiteral("login"))
        handleLogin(socket, object);
    else if (type == QStringLiteral("message"))
        handleMessage(socket, object);
    else if (type == QStringLiteral("private"))
        handlePrivate(socket, object);
    else
        appendLog(QStringLiteral("未知消息类型：%1").arg(type));
}

void ServerWindow::handleLogin(QTcpSocket *socket, const QJsonObject &object)
{
    const QString username = object.value(QStringLiteral("username")).toString().trimmed();

    if (username.isEmpty()) {
        appendLog(QStringLiteral("登录失败：昵称为空（%1）。").arg(clientAddress(socket)));
        return;
    }

    const QString oldName = m_clients.value(socket);
    if (!oldName.isEmpty()) {
        appendLog(QStringLiteral("重复登录已忽略：%1 当前昵称为 %2。")
                      .arg(clientAddress(socket), oldName));
        return;
    }

    // 昵称唯一，避免多客户端用户列表出现重名
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        if (it.key() != socket && it.value() == username) {
            QJsonObject error;
            error.insert(QStringLiteral("type"), QStringLiteral("loginerror"));
            error.insert(QStringLiteral("text"),
                         QStringLiteral("昵称“%1”已被使用，请更换昵称。").arg(username));
            sendJsonTo(socket, error);
            appendLog(QStringLiteral("登录被拒绝：昵称“%1”已被占用（%2）。")
                          .arg(username, clientAddress(socket)));
            return;
        }
    }

    m_clients[socket] = username;
    appendLog(QStringLiteral("用户登录：%1（%2）。")
                  .arg(username, clientAddress(socket)));

    QJsonObject newUser;
    newUser.insert(QStringLiteral("type"), QStringLiteral("newuser"));
    newUser.insert(QStringLiteral("username"), username);
    broadcastJson(newUser);

    sendUserList();
}

void ServerWindow::handleMessage(QTcpSocket *socket, const QJsonObject &object)
{
    const QString text = object.value(QStringLiteral("text")).toString();
    if (text.isEmpty()) {
        appendLog(QStringLiteral("收到空消息，已忽略（%1）。").arg(clientLabel(socket)));
        return;
    }

    // 以服务器保存的昵称为准，客户端未登录时退回 JSON 中的 sender
    QString sender = m_clients.value(socket);
    if (sender.isEmpty())
        sender = object.value(QStringLiteral("sender")).toString().trimmed();
    if (sender.isEmpty())
        sender = QStringLiteral("匿名");

    QJsonObject message;
    message.insert(QStringLiteral("type"), QStringLiteral("message"));
    message.insert(QStringLiteral("sender"), sender);
    message.insert(QStringLiteral("text"), text);

    appendLog(QStringLiteral("广播消息：%1：%2").arg(sender, text));
    broadcastJson(message);
}

void ServerWindow::handlePrivate(QTcpSocket *socket, const QJsonObject &object)
{
    const QString target = object.value(QStringLiteral("target")).toString().trimmed();
    const QString text = object.value(QStringLiteral("text")).toString();
    const QString sender = m_clients.value(socket);

    if (sender.isEmpty()) {
        appendLog(QStringLiteral("未登录用户尝试发送私聊，已拒绝。"));
        return;
    }

    if (target.isEmpty() || text.isEmpty()) {
        appendLog(QStringLiteral("收到非法私聊请求（%1）。").arg(sender));
        return;
    }

    // 在 m_clients 里查找 target 对应的 socket
    QTcpSocket *targetSocket = nullptr;
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        if (it.value() == target && it.key() != socket) {
            targetSocket = it.key();
            break;
        }
    }

    if (!targetSocket) {
        // 目标不在线，给 sender 回一个提示
        QJsonObject notice;
        notice.insert(QStringLiteral("type"), QStringLiteral("notice"));
        notice.insert(QStringLiteral("text"),
                      QStringLiteral("用户“%1”当前不在线。").arg(target));
        sendJsonTo(socket, notice);
        appendLog(QStringLiteral("私聊失败：%1 -> %2（目标不在线）。").arg(sender, target));
        return;
    }

    QJsonObject privateMsg;
    privateMsg.insert(QStringLiteral("type"), QStringLiteral("private"));
    privateMsg.insert(QStringLiteral("sender"), sender);
    privateMsg.insert(QStringLiteral("target"), target);
    privateMsg.insert(QStringLiteral("text"), text);

    // 转发给目标
    sendJsonTo(targetSocket, privateMsg);
    // 回显给发送者，用于本地确认
    sendJsonTo(socket, privateMsg);

    appendLog(QStringLiteral("私聊：%1 -> %2：%3").arg(sender, target, text));
}

void ServerWindow::broadcastJson(const QJsonObject &object)
{
    const QByteArray data = QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n';

    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        QTcpSocket *socket = it.key();
        if (socket->state() == QAbstractSocket::ConnectedState)
            socket->write(data);
    }
}

void ServerWindow::sendJsonTo(QTcpSocket *socket, const QJsonObject &object)
{
    if (socket->state() != QAbstractSocket::ConnectedState)
        return;

    socket->write(QJsonDocument(object).toJson(QJsonDocument::Compact) + '\n');
    socket->flush();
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
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        if (!it.value().isEmpty())
            users.append(it.value());
    }
    users.sort();
    return users;
}

QString ServerWindow::clientAddress(QTcpSocket *socket) const
{
    return QStringLiteral("%1:%2")
        .arg(socket->peerAddress().toString())
        .arg(socket->peerPort());
}

QString ServerWindow::clientLabel(QTcpSocket *socket) const
{
    const QString name = m_clients.value(socket);
    return name.isEmpty() ? clientAddress(socket)
                          : QStringLiteral("%1(%2)").arg(name, clientAddress(socket));
}

void ServerWindow::onClientDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    const QString username = m_clients.value(socket);
    const QString label = clientLabel(socket);
    m_clients.remove(socket);
    m_buffers.remove(socket);

    appendLog(QStringLiteral("客户端断开：%1，当前连接数 %2。")
                  .arg(label).arg(m_clients.size()));

    if (!username.isEmpty()) {
        QJsonObject leftUser;
        leftUser.insert(QStringLiteral("type"), QStringLiteral("leftuser"));
        leftUser.insert(QStringLiteral("username"), username);
        broadcastJson(leftUser);

        // 断开后立即重发在线列表，保证其余客户端的列表一致
        sendUserList();
    }

    socket->deleteLater();
}
