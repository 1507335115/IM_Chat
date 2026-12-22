#pragma once

#include<cstdint>
#include<cstddef>
#include<string>

namespace Protocal {
	//包头长度：4字节表示包体长度，2字节表示包类型
	constexpr size_t PACKET_BODY_LEN = 4;
	constexpr size_t PACKET_TYPE_LEN = 2;
	//单包最大允许的包体长度1MB
	constexpr size_t MAX_BODY_SIZE = 1024 * 1024;

	enum class MsgType : uint16_t {
		LOGIN_REQ = 1,
		LOGIN_REP = 2,
		CHAT_TEXT = 3,
		SYS_NOTICE = 4,
		FILE_OFFER =5,
		//"file_id|sender|filename|file_size"
		FILE_UPLOAD_START = 6,   // 发送者 -> 服务端：请求上传 "filename|file_size"
		FILE_UPLOAD_ACK = 7,   // 服务端 -> 发送者：允许上传 "OK:file_id" 或 "ERR:原因"
		FILE_UPLOAD_DATA = 8,   // 发送者 -> 服务端：文件分片 "[4B大端file_id][字节块]"
		FILE_UPLOAD_END = 9,   // 发送者 -> 服务端：上传完毕 "file_id"
		FILE_DOWNLOAD_REQ = 10,  // 下载者 -> 服务端：请求下载 "file_id"
		FILE_DOWNLOAD_START = 11,  // 服务端 -> 下载者：开始下发 "file_id|filename|file_size" 或 "ERR:原因"
		FILE_DOWNLOAD_DATA = 12,  // 服务端 -> 下载者：文件分片 "[4B大端file_id][字节块]"
		FILE_DOWNLOAD_END = 13,   // 服务端 -> 下载者：下发完毕 "file_id"
		USER_LIST_REQ = 14,
		USER_LIST_REP = 15// 服务端 -> 全员：当前在线用户名列表，用 '|' 分隔，如 "Alice|Bob|Charlie"
	};

	//一个包
	struct Packet {
		MsgType type;
		std::string body;
	};

	enum class UnpackStatus {
		OK,
		INCOMPLETE,//没读完
		INVALID//非法
	};

	//打包
	std::string pack(MsgType type, const std::string& body);
	//拆包
	UnpackStatus unpack(std::string& recv_buf, Packet& out_packet);
}