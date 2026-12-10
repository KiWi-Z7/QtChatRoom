#include "clienttask.h"
#include "serverwindow.h"

#include <QDebug>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMetaObject>
#include <QTcpSocket>
#include <QThread>

ClientTask::ClientTask(qintptr descriptor, ServerWindow *server)
    : m_descriptor(descriptor)
    , m_server(server)
{
}

ClientTask::~ClientTask()
{
}

void ClientTask::enqueueJson(const QByteArray &line)
{
    QMutexLocker locker(&m_mutex);
    if (m_stop)
        return;
    m_outBuffer.append(line);
    if (!m_outBuffer.endsWith('\n'))
        m_outBuffer.append('\n');
}

void ClientTask::stop()
{
    QMutexLocker locker(&m_mutex);
    m_stop = true;
}

void ClientTask::log(const QString &text)
{
    ServerWindow *server = m_server;
    QMetaObject::invokeMethod(server, [server, text]() {
        server->logText(text);
    }, Qt::QueuedConnection);
}

void ClientTask::run()
{
    // 注意：套接字必须在工作线程中创建，才能在工作线程内直接收发
    QTcpSocket socket;
    if (!socket.setSocketDescriptor(m_descriptor)) {
        log(QStringLiteral("连接初始化失败，描述符 %1 已被丢弃。")
                .arg(QString::number(m_descriptor)));
        QMetaObject::invokeMethod(m_server, [this]() {
            m_server->handleTaskClosed(this);
        }, Qt::BlockingQueuedConnection);
        return;
    }

    m_address = QStringLiteral("%1:%2")
                    .arg(socket.peerAddress().toString())
                    .arg(socket.peerPort());
    log(QStringLiteral("客户端已连接：%1（工作线程 %2）。")
            .arg(m_address, QString::number(quintptr(QThread::currentThreadId()), 16)));

    while (true) {
        {
            QMutexLocker locker(&m_mutex);
            if (m_stop)
                break;
        }

        if (socket.state() != QAbstractSocket::ConnectedState)
            break;

        // 短超时轮询：既能及时读到数据，也能及时发现停止标志
        socket.waitForReadyRead(50);

        // 把主线程广播过来的数据一次性发出
        {
            QMutexLocker locker(&m_mutex);
            if (!m_outBuffer.isEmpty()) {
                socket.write(m_outBuffer);
                socket.flush();
                m_outBuffer.clear();
            }
        }

        const QByteArray chunk = socket.readAll();
        if (!chunk.isEmpty()) {
            m_inBuffer.append(chunk);
            processBuffer();
        }
    }

    socket.abort();

    // 同步通知主线程移除该连接，保证主线程不会拿到已析构的指针
    QMetaObject::invokeMethod(m_server, [this]() {
        m_server->handleTaskClosed(this);
    }, Qt::BlockingQueuedConnection);
}

void ClientTask::processBuffer()
{
    int index = m_inBuffer.indexOf('\n');
    while (index >= 0) {
        QByteArray line = m_inBuffer.left(index);
        m_inBuffer.remove(0, index + 1);
        if (line.endsWith('\r'))
            line.chop(1);

        if (!line.trimmed().isEmpty())
            handleJsonLine(line);

        index = m_inBuffer.indexOf('\n');
    }
}

void ClientTask::handleJsonLine(const QByteArray &line)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);

    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        log(QStringLiteral("来自 %1 的数据解析失败：%2")
                .arg(m_address, parseError.errorString()));
        return;
    }

    const QJsonObject object = document.object();
    const QString type = object.value(QStringLiteral("type")).toString();

    if (type == QStringLiteral("login")) {
        const QString username = object.value(QStringLiteral("username")).toString().trimmed();

        QString error;
        QMetaObject::invokeMethod(m_server, [this, &error, username]() {
            error = m_server->handleTaskLogin(this, username);
        }, Qt::BlockingQueuedConnection);

        if (!error.isEmpty()) {
            QJsonObject reply;
            reply.insert(QStringLiteral("type"), QStringLiteral("loginerror"));
            reply.insert(QStringLiteral("text"), error);
            enqueueJson(QJsonDocument(reply).toJson(QJsonDocument::Compact));
        }
    } else if (type == QStringLiteral("message")) {
        const QString text = object.value(QStringLiteral("text")).toString();
        QMetaObject::invokeMethod(m_server, [this, text]() {
            m_server->handleTaskMessage(this, text);
        }, Qt::BlockingQueuedConnection);
    } else if (type == QStringLiteral("private")) {
        const QString target = object.value(QStringLiteral("target")).toString().trimmed();
        const QString text = object.value(QStringLiteral("text")).toString();
        QMetaObject::invokeMethod(m_server, [this, target, text]() {
            m_server->handleTaskPrivate(this, target, text);
        }, Qt::BlockingQueuedConnection);
    } else {
        log(QStringLiteral("未知消息类型：%1（来自 %2）。").arg(type, m_address));
    }
}
