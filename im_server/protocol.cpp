#include"protocol.h"
#include<arpa/inet.h>
#include<cstring>

namespace Protocal {

	//打包
	std::string pack(MsgType type, const std::string& body) {

		uint32_t body_len = htonl(body.length());
		uint16_t msg_type = htons(static_cast<uint16_t>(type));

		std::string pkt;
		pkt.append((char*) &body_len, PACKET_BODY_LEN);
		pkt.append((char*) &msg_type, PACKET_TYPE_LEN);
		pkt.append(body);
		return pkt;
	}

	//拆包
	UnpackStatus unpack(std::string& recv_buf, Packet& out_packet) {

		if(recv_buf.length() < PACKET_TYPE_LEN+ PACKET_BODY_LEN)
			return UnpackStatus::INCOMPLETE;

		uint32_t  body_len = 0;
		uint16_t  msg_type = 0;
		
		memcpy(&body_len, recv_buf.data(), PACKET_BODY_LEN);
		memcpy(&msg_type, recv_buf.data() + PACKET_BODY_LEN, PACKET_TYPE_LEN);

		body_len = ntohl(body_len);
		msg_type = ntohs(msg_type);

		if (body_len > MAX_BODY_SIZE)
			return UnpackStatus::INVALID;

		if (recv_buf.length() < PACKET_BODY_LEN + PACKET_TYPE_LEN + body_len)
			return UnpackStatus::INCOMPLETE;

		out_packet.type = static_cast<MsgType>(msg_type);
		out_packet.body = recv_buf.substr(PACKET_BODY_LEN + PACKET_TYPE_LEN, body_len);
		
		recv_buf.erase(0, PACKET_BODY_LEN + PACKET_TYPE_LEN + body_len);
		return UnpackStatus::OK;
	}
}