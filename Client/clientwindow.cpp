#include "clientwindow.h"
#include "ui_clientwindow.h"

#include <QDebug>
#include <QMessageBox>
#include <QTcpSocket>
#include <QTime>

ClientWindow::ClientWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ClientWindow)
{
    ui->setupUi(this);

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected,
            this, &ClientWindow::onConnected);
    connect(m_socket, &QTcpSocket::disconnected,
            this, &ClientWindow::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead,
            this, &ClientWindow::onReadyRead);
    connect(m_socket,
            QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::error),
            this, &ClientWindow::onSocketError);

    connect(ui->btnLogin, &QPushButton::clicked,
            this, &ClientWindow::onLoginClicked);
    connect(ui->lineEditNickname, &QLineEdit::returnPressed,
            this, &ClientWindow::onLoginClicked);
    connect(ui->btnSend, &QPushButton::clicked,
            this, &ClientWindow::onSendClicked);
    connect(ui->lineEditInput, &QLineEdit::returnPressed,
            this, &ClientWindow::onSendClicked);
    connect(ui->btnQuit, &QPushButton::clicked,
            this, &ClientWindow::onQuitClicked);

    ui->statusbar->showMessage(QStringLiteral("未连接"));
    appendMessage(QStringLiteral("请输入服务器地址和昵称后登录。"));
}

ClientWindow::~ClientWindow()
{
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        m_socket->disconnect(this);
        m_socket->abort();
    }
    delete ui;
}

void ClientWindow::appendMessage(const QString &text)
{
    const QString line = QStringLiteral("[%1] %2")
                             .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), text);
    ui->textEditMessages->append(line);
    qDebug().noquote() << line;
}

void ClientWindow::onLoginClicked()
{
    if (ui->stack->currentWidget() != ui->pageLogin)
        return;

    const QString host = ui->lineEditHost->text().trimmed();
    const QString nickname = ui->lineEditNickname->text().trimmed();

    if (host.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("登录提示"),
                             QStringLiteral("请填写服务器IP地址。"));
        ui->lineEditHost->setFocus();
        return;
    }

    if (nickname.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("登录提示"),
                             QStringLiteral("请填写聊天昵称。"));
        ui->lineEditNickname->setFocus();
        return;
    }

    m_nickname = nickname;
    ui->btnLogin->setEnabled(false);
    ui->statusbar->showMessage(QStringLiteral("正在连接 %1:%2 ...")
                                   .arg(host).arg(ui->spinBoxPort->value()));
    appendMessage(QStringLiteral("正在连接服务器 %1:%2 ...")
                      .arg(host).arg(ui->spinBoxPort->value()));

    m_socket->connectToHost(host, quint16(ui->spinBoxPort->value()));
}

void ClientWindow::onConnected()
{
    ui->btnLogin->setEnabled(true);
    ui->textEditMessages->clear();
    ui->stack->setCurrentWidget(ui->pageChat);
    ui->statusbar->showMessage(QStringLiteral("已连接：%1:%2")
                                   .arg(m_socket->peerName()).arg(m_socket->peerPort()));
    appendMessage(QStringLiteral("已连接服务器，当前昵称：%1。").arg(m_nickname));
    ui->lineEditInput->setFocus();
}

void ClientWindow::onDisconnected()
{
    if (m_manualDisconnect) {
        m_manualDisconnect = false;
        return;
    }

    if (ui->stack->currentWidget() == ui->pageChat) {
        backToLogin();
        QMessageBox::warning(this, QStringLiteral("连接断开"),
                             QStringLiteral("与服务器的连接已断开。"));
    }
}

void ClientWindow::onReadyRead()
{
    m_readBuffer.append(m_socket->readAll());

    int index = m_readBuffer.indexOf('\n');
    while (index >= 0) {
        QByteArray line = m_readBuffer.left(index);
        m_readBuffer.remove(0, index + 1);
        if (line.endsWith('\r'))
            line.chop(1);

        const QString text = QString::fromUtf8(line);
        if (!text.trimmed().isEmpty())
            appendMessage(text);

        index = m_readBuffer.indexOf('\n');
    }
}

void ClientWindow::onSocketError(QAbstractSocket::SocketError)
{
    if (ui->stack->currentWidget() != ui->pageLogin)
        return;

    ui->btnLogin->setEnabled(true);
    ui->statusbar->showMessage(QStringLiteral("连接失败：%1").arg(m_socket->errorString()));
    appendMessage(QStringLiteral("连接失败：%1").arg(m_socket->errorString()));

    QMessageBox::warning(this, QStringLiteral("连接失败"),
                         QStringLiteral("无法连接服务器：\n%1").arg(m_socket->errorString()));
}

void ClientWindow::onSendClicked()
{
    if (ui->stack->currentWidget() != ui->pageChat)
        return;

    const QString text = ui->lineEditInput->text().trimmed();
    if (text.isEmpty())
        return;

    if (m_socket->state() != QAbstractSocket::ConnectedState) {
        QMessageBox::warning(this, QStringLiteral("发送失败"),
                             QStringLiteral("当前未连接服务器。"));
        return;
    }

    // part4 先发送纯文本行，服务器原样广播；part6 起改为 JSON
    m_socket->write(text.toUtf8() + '\n');
    m_socket->flush();
    ui->lineEditInput->clear();
    ui->lineEditInput->setFocus();
}

void ClientWindow::onQuitClicked()
{
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, QStringLiteral("退出聊天室"),
        QStringLiteral("确定要退出聊天室吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (answer != QMessageBox::Yes)
        return;

    m_manualDisconnect = true;
    if (m_socket->state() != QAbstractSocket::UnconnectedState)
        m_socket->disconnectFromHost();

    backToLogin();
}

void ClientWindow::backToLogin()
{
    m_nickname.clear();
    m_readBuffer.clear();
    ui->stack->setCurrentWidget(ui->pageLogin);
    ui->lineEditNickname->clear();
    ui->lineEditInput->clear();
    ui->textEditMessages->clear();
    ui->listWidgetUsers->clear();
    ui->btnLogin->setEnabled(true);
    ui->statusbar->showMessage(QStringLiteral("未连接"));
    ui->lineEditNickname->setFocus();
}
