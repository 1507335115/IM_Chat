#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H

#include<QObject>
#include<QTcpSocket>
#include<QByteArray>
#include<QString>
#include"protocol.h"


class TcpClient:public QObject{
    Q_OBJECT

private:
    QTcpSocket* socket_;
    QByteArray recv_buf_;

public:
    explicit TcpClient(QObject* parent = nullptr);

    //连接与断开服务器
    void connect_to_server(const QString& host,quint16 port);
    void disconnect_from_server();

    //打包并发送一条消息
    bool send_packet(Protocol::MsgType type,const QByteArray& body);

    //判断是否连接
    bool is_connected() const;

signals:
    void connected();
    void disconnected();
    void error_occurred(const QString& reason);
    void packet_received(const Protocol::Packet& pkt);

private slots:
    //接受内部Tcp事件
    void handle_ready_read();
    void handle_socket_error(QAbstractSocket::SocketError err);
    void handle_disconnect();
};

#endif // TCP_CLIENT_H
