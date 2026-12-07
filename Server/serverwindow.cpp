#include "serverwindow.h"
#include "ui_serverwindow.h"

#include <QDebug>
#include <QTime>

ServerWindow::ServerWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ServerWindow)
{
    ui->setupUi(this);

    connect(ui->btnStartStop, &QPushButton::clicked,
            this, &ServerWindow::onStartStopClicked);

    appendLog(QStringLiteral("服务器程序已启动，等待开始监听。"));
    ui->statusbar->showMessage(QStringLiteral("赵琦  2024414290141"));
}

ServerWindow::~ServerWindow()
{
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
    if (!m_running) {
        m_running = true;
        ui->btnStartStop->setText(QStringLiteral("停止服务器"));
        ui->spinBoxPort->setEnabled(false);
        ui->lblStatus->setText(QStringLiteral("监听中（模拟）：端口 %1")
                                   .arg(ui->spinBoxPort->value()));
        ui->lblStatus->setStyleSheet(QStringLiteral("color:#67c23a;"));
        appendLog(QStringLiteral("模拟启动服务器，准备监听端口 %1。")
                      .arg(ui->spinBoxPort->value()));
    } else {
        m_running = false;
        ui->btnStartStop->setText(QStringLiteral("启动服务器"));
        ui->spinBoxPort->setEnabled(true);
        ui->lblStatus->setText(QStringLiteral("未启动"));
        ui->lblStatus->setStyleSheet(QStringLiteral("color:#909399;"));
        appendLog(QStringLiteral("模拟停止服务器。"));
    }
}
