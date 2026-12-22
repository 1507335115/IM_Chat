#include"protocol.h"
#include<QtEndian>
#include<cstring>

namespace Protocol{

QByteArray pack(MsgType type , const QByteArray& body){
    quint32 body_len = body.length();
    quint16 msg_type = static_cast<quint16>(type);
    body_len = qToBigEndian(body_len);
    msg_type = qToBigEndian(msg_type);

    QByteArray pkt;
    pkt.append((const char*)&body_len,PACKET_BODY_LEN);
    pkt.append((const char*)&msg_type,PACKET_TYPE_LEN);
    pkt.append(body);

    return pkt;
}

UnPackStatus unpack(QByteArray& recv_buf,Packet& out_packet){
    if(recv_buf.length()<PACKET_BODY_LEN+PACKET_TYPE_LEN)
        return UnPackStatus::INCOMPLETE;

    quint32 body_len = 0;
    quint16 msg_type = 0;
    memcpy(&body_len,recv_buf.data(),PACKET_BODY_LEN);
    memcpy(&msg_type,recv_buf.data()+PACKET_BODY_LEN,PACKET_TYPE_LEN);
    body_len=qFromBigEndian(body_len);
    msg_type=qFromBigEndian(msg_type);

    if(body_len>MAX_BODY_SIZE)
        return UnPackStatus::INVALID;
    if(recv_buf.length()<body_len+PACKET_BODY_LEN+PACKET_TYPE_LEN)
        return UnPackStatus::INCOMPLETE;

    out_packet.type=static_cast<MsgType>(msg_type);
    out_packet.body=recv_buf.mid(PACKET_TYPE_LEN+PACKET_BODY_LEN,body_len);
    recv_buf.remove(0,PACKET_BODY_LEN+PACKET_TYPE_LEN+body_len);

    return UnPackStatus::OK;
}
}
