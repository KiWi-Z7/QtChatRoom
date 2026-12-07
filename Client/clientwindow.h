#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QMainWindow>

namespace Ui {
class ClientWindow;
}

class ClientWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit ClientWindow(QWidget *parent = nullptr);
    ~ClientWindow();

private slots:
    void onLoginClicked();
    void onSendClicked();
    void onQuitClicked();

private:
    void appendMessage(const QString &text);
    void backToLogin();

    Ui::ClientWindow *ui;
    QString m_nickname;
};

#endif // CLIENTWINDOW_H
