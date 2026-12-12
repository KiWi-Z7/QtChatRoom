#ifndef CLIENTTASK_H
#define CLIENTTASK_H

#include <QByteArray>
#include <QMutex>
#include <QRunnable>
#include <QString>

class ServerWindow;

// 一个客户端连接对应一个 ClientTask，交给 QThreadPool 的工作线程执行。
// 套接字的读写全部发生在工作线程，服务器共享状态（用户列表等）通过
// BlockingQueuedConnection 回到主线程处理，避免跨线程访问。
class ClientTask : public QRunnable
{
public:
    ClientTask(qintptr descriptor, ServerWindow *server);
    ~ClientTask() override;

    void run() override;

    // 供服务器在主线程调用：线程安全地把数据追加到发送队列
    void enqueueJson(const QByteArray &line);
    // 线程安全地请求结束该连接
    void stop();

    QString address() const
    {
        QMutexLocker locker(&m_mutex);
        return m_address;
    }

private:
    void processBuffer();
    void handleJsonLine(const QByteArray &line);
    void log(const QString &text);

    qintptr m_descriptor;
    ServerWindow *m_server;
    QString m_address;

    mutable QMutex m_mutex;   // 保护 m_outBuffer、m_address、m_stop（address() 为 const）
    QByteArray m_outBuffer;   // 待发送数据（主线程写入，工作线程取走）
    QByteArray m_inBuffer;    // 已接收数据（仅工作线程访问）
    bool m_stop = false;
};

#endif // CLIENTTASK_H
