#include "logindialog.h"
#include "ui_logindialog.h"
#include<QMessageBox>

LoginDialog::LoginDialog(TcpClient* client_,QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::LoginDialog)
{
    ui->setupUi(this);
    this->client_ = client_;
    connect(ui->btnConnect, &QPushButton::clicked, this, &LoginDialog::onBtnConnectClicked);
    connect(this->client_,&TcpClient::connected,this,&LoginDialog::handle_connected);
    connect(this->client_,&TcpClient::packet_received,this,&LoginDialog::handle_packet_received);
    connect(this->client_,&TcpClient::error_occurred,this,&LoginDialog::handle_error_occurred);
}

LoginDialog::~LoginDialog()
{
    delete ui;
}

//获取用户名
QString LoginDialog::get_username() const{
    return username_;
}

//槽
void LoginDialog::onBtnConnectClicked()
{
    QString input_ip = ui->editIp->text().trimmed();
    bool port_ok = false;
    quint16 input_port = ui->editPort->text().toUShort(&port_ok);
    QString input_username = ui->editUsername->text().trimmed();

    if(input_ip.isEmpty()||!port_ok||input_port<1024||input_username.isEmpty()||input_username.contains('|')){
        QMessageBox::warning(this,"警告","输入错误！");
        return;
    }
    if(ui->comboProtocol->currentText()!="TCP"){
        QMessageBox::warning(this,"提示","目前仅支持TCP协议！");
        return;
    }

    username_ = input_username;
    ui->btnConnect->setEnabled(false);
    ui->labelStatus->setText("连接中...");
    client_->connect_to_server(input_ip,input_port);
}
void LoginDialog::handle_connected(){
    ui->labelStatus->setText("握手成功");
    //发送登录请求
    client_->send_packet(Protocol::MsgType::LOGIN_REQ,username_.toUtf8());
}
void LoginDialog::handle_packet_received(const Protocol::Packet& pkt){
    if(pkt.type==Protocol::MsgType::LOGIN_REP){
        QString rep = QString::fromUtf8(pkt.body);
        if(rep.startsWith("OK")){
            disconnect(client_,nullptr,this,nullptr);
            accept();
        }
        else{//登陆失败
            ui->btnConnect->setEnabled(true);
            ui->labelStatus->setText("登陆失败");
            QMessageBox::warning(this,"登陆失败",rep);
            client_->disconnect_from_server();
        }
    }

}
void LoginDialog::handle_error_occurred(const QString& reason){
    ui->btnConnect->setEnabled(true);
    ui->labelStatus->setText("连接错误");
    QMessageBox::warning(this,"连接错误",reason);
}

