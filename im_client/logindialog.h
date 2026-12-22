#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>
#include"tcp_client.h"

namespace Ui {
class LoginDialog;
}

class LoginDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LoginDialog(TcpClient* client,QWidget *parent = nullptr);
    ~LoginDialog();

    //获取用户名
    QString get_username() const;

private slots:
    void onBtnConnectClicked();
    void handle_connected();
    void handle_packet_received(const Protocol::Packet& pkt);
    void handle_error_occurred(const QString& reason);

private:
    Ui::LoginDialog *ui;

    TcpClient* client_;
    QString username_;
};

#endif // LOGINDIALOG_H
