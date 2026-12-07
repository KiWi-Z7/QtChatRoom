#include "clientwindow.h"
#include "ui_clientwindow.h"

#include <QDebug>
#include <QMessageBox>
#include <QTime>

ClientWindow::ClientWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ClientWindow)
{
    ui->setupUi(this);

    connect(ui->btnLogin, &QPushButton::clicked,
            this, &ClientWindow::onLoginClicked);
    connect(ui->btnSend, &QPushButton::clicked,
            this, &ClientWindow::onSendClicked);
    connect(ui->lineEditInput, &QLineEdit::returnPressed,
            this, &ClientWindow::onSendClicked);
    connect(ui->btnQuit, &QPushButton::clicked,
            this, &ClientWindow::onQuitClicked);

    ui->statusbar->showMessage(QStringLiteral("未连接"));
    appendMessage(QStringLiteral("界面调试模式：尚未连接服务器。"));
}

ClientWindow::~ClientWindow()
{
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
    ui->textEditMessages->clear();
    ui->stack->setCurrentWidget(ui->pageChat);
    ui->statusbar->showMessage(QStringLiteral("已登录（模拟）：%1").arg(nickname));
    appendMessage(QStringLiteral("欢迎 %1 进入聊天室（调试模式）。").arg(nickname));
    appendMessage(QStringLiteral("服务器地址：%1:%2")
                      .arg(host).arg(ui->spinBoxPort->value()));
    ui->lineEditInput->setFocus();
}

void ClientWindow::onSendClicked()
{
    if (ui->stack->currentWidget() != ui->pageChat)
        return;

    const QString text = ui->lineEditInput->text().trimmed();
    if (text.isEmpty())
        return;

    appendMessage(QStringLiteral("%1：%2").arg(m_nickname, text));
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

    backToLogin();
}

void ClientWindow::backToLogin()
{
    m_nickname.clear();
    ui->stack->setCurrentWidget(ui->pageLogin);
    ui->lineEditNickname->clear();
    ui->lineEditInput->clear();
    ui->textEditMessages->clear();
    ui->listWidgetUsers->clear();
    ui->statusbar->showMessage(QStringLiteral("未连接"));
    appendMessage(QStringLiteral("已退出聊天室（调试模式）。"));
    ui->lineEditNickname->setFocus();
}
