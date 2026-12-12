#include "clientwindow.h"
#include "ui_clientwindow.h"

#include <QDebug>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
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
    connect(ui->listWidgetUsers, &QListWidget::itemClicked,
            this, &ClientWindow::onUserClicked);
    connect(ui->listWidgetUsers, &QListWidget::itemDoubleClicked,
            this, &ClientWindow::onUserDoubleClicked);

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
    m_readBuffer.clear();
    m_manualDisconnect = false;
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
    ui->listWidgetUsers->clear();
    ui->stack->setCurrentWidget(ui->pageChat);
    ui->statusbar->showMessage(QStringLiteral("已连接：%1:%2")
                                   .arg(m_socket->peerAddress().toString())
                                   .arg(m_socket->peerPort()));
    appendMessage(QStringLiteral("已连接服务器，当前昵称：%1。").arg(m_nickname));

    QJsonObject login;
    login.insert(QStringLiteral("type"), QStringLiteral("login"));
    login.insert(QStringLiteral("username"), m_nickname);
    m_socket->write(QJsonDocument(login).toJson(QJsonDocument::Compact) + '\n');
    m_socket->flush();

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

        if (!line.trimmed().isEmpty())
            handleJsonLine(line);

        index = m_readBuffer.indexOf('\n');
    }
}

void ClientWindow::handleJsonLine(const QByteArray &line)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(line, &parseError);

    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        appendMessage(QStringLiteral("收到无法解析的数据：%1")
                          .arg(QString::fromUtf8(line)));
        return;
    }

    const QJsonObject object = document.object();
    const QString type = object.value(QStringLiteral("type")).toString();

    if (type == QStringLiteral("message")) {
        const QString sender = object.value(QStringLiteral("sender")).toString();
        const QString text = object.value(QStringLiteral("text")).toString();
        appendMessage(QStringLiteral("%1：%2").arg(sender, text));
    } else if (type == QStringLiteral("private")) {
        const QString sender = object.value(QStringLiteral("sender")).toString();
        const QString text = object.value(QStringLiteral("text")).toString();
        appendMessage(QStringLiteral("[私聊] %1：%2").arg(sender, text));
    } else if (type == QStringLiteral("notice")) {
        const QString text = object.value(QStringLiteral("text")).toString();
        appendMessage(QStringLiteral("【系统提示】%1").arg(text));
    } else if (type == QStringLiteral("newuser")) {
        const QString username = object.value(QStringLiteral("username")).toString();
        appendMessage(QStringLiteral("%1 加入了聊天室。").arg(username));
    } else if (type == QStringLiteral("leftuser")) {
        const QString username = object.value(QStringLiteral("username")).toString();
        appendMessage(QStringLiteral("%1 离开了聊天室。").arg(username));
    } else if (type == QStringLiteral("loginerror")) {
        const QString text = object.value(QStringLiteral("text")).toString();
        QMessageBox::warning(this, QStringLiteral("登录被拒绝"), text);
        m_manualDisconnect = true;
        if (m_socket->state() != QAbstractSocket::UnconnectedState)
            m_socket->disconnectFromHost();
        backToLogin();
    } else if (type == QStringLiteral("userlist")) {
        updateUserList(object.value(QStringLiteral("userlist")).toArray());
    } else {
        appendMessage(QStringLiteral("收到未知消息类型：%1").arg(type));
    }
}

void ClientWindow::updateUserList(const QJsonArray &users)
{
    ui->listWidgetUsers->clear();

    for (const QJsonValue &value : users) {
        const QString name = value.toString();
        if (!name.isEmpty())
            ui->listWidgetUsers->addItem(name);
    }

    // 如果当前私聊目标已经离线，自动切回公聊
    if (!m_currentPrivateTarget.isEmpty()) {
        bool stillOnline = false;
        for (const QJsonValue &value : users) {
            if (value.toString() == m_currentPrivateTarget) {
                stillOnline = true;
                break;
            }
        }
        if (!stillOnline)
            m_currentPrivateTarget.clear();
    }

    updateStatusMessage();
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

    QJsonObject message;
    message.insert(QStringLiteral("sender"), m_nickname);
    message.insert(QStringLiteral("text"), text);

    if (!m_currentPrivateTarget.isEmpty()) {
        message.insert(QStringLiteral("type"), QStringLiteral("private"));
        message.insert(QStringLiteral("target"), m_currentPrivateTarget);
    } else {
        message.insert(QStringLiteral("type"), QStringLiteral("message"));
    }

    m_socket->write(QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n');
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
    m_currentPrivateTarget.clear();
    m_readBuffer.clear();
    // 套接字可能早已处于未连接状态（不会再触发 disconnected），
    // 这里一并复位，避免标志残留导致下一次异常断开被忽略
    m_manualDisconnect = false;
    ui->stack->setCurrentWidget(ui->pageLogin);
    ui->lineEditNickname->clear();
    ui->lineEditInput->clear();
    ui->textEditMessages->clear();
    ui->listWidgetUsers->clear();
    ui->btnLogin->setEnabled(true);
    ui->statusbar->showMessage(QStringLiteral("未连接"));
    ui->lineEditNickname->setFocus();
}

void ClientWindow::updateStatusMessage()
{
    const int onlineCount = ui->listWidgetUsers->count();
    QString base = QStringLiteral("已连接：%1:%2    在线 %3 人")
                       .arg(m_socket->peerAddress().toString())
                       .arg(m_socket->peerPort())
                       .arg(onlineCount);

    if (!m_currentPrivateTarget.isEmpty())
        base += QStringLiteral("    私聊模式 → %1").arg(m_currentPrivateTarget);

    ui->statusbar->showMessage(base);
}

void ClientWindow::onUserClicked()
{
    const QListWidgetItem *item = ui->listWidgetUsers->currentItem();
    if (!item)
        return;

    const QString name = item->text();
    // 点击自己不做处理
    if (name == m_nickname)
        return;

    // 如果点击的是当前私聊目标，单击切回公聊
    if (name == m_currentPrivateTarget) {
        m_currentPrivateTarget.clear();
        appendMessage(QStringLiteral("已切换为公聊模式。"));
    } else {
        // 单击其他用户也切换私聊（比双击更快手）
        m_currentPrivateTarget = name;
        appendMessage(QStringLiteral("已切换为私聊模式：%1。").arg(name));
    }
    updateStatusMessage();
}

void ClientWindow::onUserDoubleClicked()
{
    const QListWidgetItem *item = ui->listWidgetUsers->currentItem();
    if (!item)
        return;

    const QString name = item->text();
    if (name == m_nickname) {
        appendMessage(QStringLiteral("不能和自己私聊哦~"));
        return;
    }

    // 双击前已经触发过单击，若目标已是当前私聊对象则无需重复设置
    if (name == m_currentPrivateTarget)
        return;

    m_currentPrivateTarget = name;
    appendMessage(QStringLiteral("已切换为私聊模式：%1。").arg(name));
    updateStatusMessage();
}
