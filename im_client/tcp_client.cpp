#include"tcp_client.h"

TcpClient::TcpClient(QObject* parent):QObject(parent){
    socket_ = new QTcpSocket(this);
    //绑定信号
    connect(socket_,&QTcpSocket::connected,this,&TcpClient::connected);
    connect(socket_,&QTcpSocket::disconnected,this,&TcpClient::handle_disconnect);
    connect(socket_,&QTcpSocket::readyRead,this,&TcpClient::handle_ready_read);
    connect(socket_,&QTcpSocket::errorOccurred,this,&TcpClient::handle_socket_error);
}

//连接与断开服务器
void TcpClient::connect_to_server(const QString& host,quint16 port){
    socket_->abort();
    recv_buf_.clear();
    socket_->connectToHost(host,port);//异步Tcp连接，触发QTcpSocket::connected信号
}
void TcpClient::disconnect_from_server(){
    socket_->disconnectFromHost();//触发QTcpSocket::disconnected
}

//打包并发送一条消息
bool TcpClient::send_packet(Protocol::MsgType type,const QByteArray& body){
    if(!is_connected())
        return 0;
    QByteArray raw = Protocol::pack(type,body);
    qint64 sent_size = socket_->write(raw);
    return sent_size==raw.size();
}

//判断是否连接
bool TcpClient::is_connected() const{
    return socket_->state() == QAbstractSocket::ConnectedState;
}

//接受内部Tcp事件
void TcpClient::handle_ready_read(){
    recv_buf_.append(socket_->readAll());
    //循环拆包
    while(1){
        Protocol::Packet pkt;
        Protocol::UnPackStatus status = Protocol::unpack(recv_buf_,pkt);
        if(status == Protocol::UnPackStatus::OK){
            emit packet_received(pkt);
            continue;
        }
        else if(status == Protocol::UnPackStatus::INCOMPLETE)
            break;
        else{
            recv_buf_.clear();
            socket_->abort();
            emit error_occurred("收到非法数据包\n");
            break;
        }
    }
}
void TcpClient::handle_socket_error(QAbstractSocket::SocketError err){
    (void) err;
    emit error_occurred(socket_->errorString());
}
void TcpClient::handle_disconnect(){
    recv_buf_.clear();
    emit disconnected();
}