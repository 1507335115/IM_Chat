#ifndef PROTOCOL_H
#define PROTOCOL_H
#include<QByteArray>
#include<QtGlobal>

namespace Protocol {

constexpr int PACKET_BODY_LEN = 4;
constexpr int PACKET_TYPE_LEN = 2;
constexpr quint32 MAX_BODY_SIZE=1024*1024;

enum class MsgType : quint16{
    LOGIN_REQ = 1,
    LOGIN_REP = 2,
    CHAT_TEXT = 3,
    SYS_NOTICE = 4,
    FILE_OFFER = 5,
    //"file_id|sender|filename|file_size"
    FILE_UPLOAD_START   = 6,   // 发送者 -> 服务端：请求上传 "filename|file_size"
    FILE_UPLOAD_ACK     = 7,   // 服务端 -> 发送者：允许上传 "OK:file_id" 或 "ERR:原因"
    FILE_UPLOAD_DATA    = 8,   // 发送者 -> 服务端：文件分片 "[4B大端file_id][字节块]"
    FILE_UPLOAD_END     = 9,   // 发送者 -> 服务端：上传完毕 "file_id"
    FILE_DOWNLOAD_REQ   = 10,  // 下载者 -> 服务端：请求下载 "file_id"
    FILE_DOWNLOAD_START = 11,  // 服务端 -> 下载者：开始下发 "file_id|filename|file_size" 或 "ERR:原因"
    FILE_DOWNLOAD_DATA  = 12,  // 服务端 -> 下载者：文件分片 "[4B大端file_id][字节块]"
    FILE_DOWNLOAD_END   = 13,   // 服务端 -> 下载者：下发完毕 "file_id"
    USER_LIST_REQ = 14,
    USER_LIST_REP =15
};

struct Packet{
    MsgType type;
    QByteArray body;
};

enum class UnPackStatus{
    OK,
    INCOMPLETE,
    INVALID
};

QByteArray pack(MsgType type , const QByteArray& body);
UnPackStatus unpack(QByteArray& recv_buf,Packet& out_packet);

}

#endif // PROTOCOL_H
