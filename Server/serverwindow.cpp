#include "serverwindow.h"
#include "ui_serverwindow.h"

#include <QDebug>
#include <QHostAddress>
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
        const QString label = QStringLiteral("%1:%2")
                                  .arg(socket->peerAddress().toString())
                                  .arg(socket->peerPort());
        m_clients.insert(socket, label);

        connect(socket, &QTcpSocket::readyRead,
                this, &ServerWindow::onClientReadyRead);
        connect(socket, &QTcpSocket::disconnected,
                this, &ServerWindow::onClientDisconnected);

        appendLog(QStringLiteral("客户端已连接：%1，当前连接数 %2。")
                      .arg(label).arg(m_clients.size()));
    }
}

void ServerWindow::onClientReadyRead()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    const QByteArray data = socket->readAll();
    const QString text = QString::fromUtf8(data).trimmed();
    if (text.isEmpty())
        return;

    appendLog(QStringLiteral("收到 %1 的数据：%2")
                  .arg(clientLabel(socket), text));

    // 本阶段先用纯文本转发，part5 起改为解析并广播 JSON
    broadcastRaw(data);
}

void ServerWindow::onClientDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket *>(sender());
    if (!socket)
        return;

    const QString label = m_clients.value(socket, QStringLiteral("未知客户端"));
    m_clients.remove(socket);
    appendLog(QStringLiteral("客户端断开：%1，当前连接数 %2。")
                  .arg(label).arg(m_clients.size()));
    socket->deleteLater();
}

void ServerWindow::broadcastRaw(const QByteArray &data)
{
    for (auto it = m_clients.constBegin(); it != m_clients.constEnd(); ++it) {
        QTcpSocket *socket = it.key();
        if (socket->state() == QAbstractSocket::ConnectedState)
            socket->write(data);
    }
}

QString ServerWindow::clientLabel(QTcpSocket *socket) const
{
    return m_clients.value(socket, QStringLiteral("未知客户端"));
}
