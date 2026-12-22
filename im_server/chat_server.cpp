#include"chat_server.h"
#include<cstdio>
#include<cstring>
#include<cstdlib>
#include<arpa/inet.h>
#include<cerrno>

ChatServer::ChatServer():server_(this) {}

//启动服务器进入事件循环
bool ChatServer::start(uint16_t port) {
	if (!file_manager_.init())
		return false;

	if (!server_.start(port))
		return 0;
	server_.run();
	return 1;
}
//停止
void ChatServer::stop() {
	server_.stop();
}

//重写继承的三个纯虚函数
void ChatServer::on_connect(int fd, const std::string& ip, uint16_t port){
	ClientInfo* client = client_manager_.add_client(fd, ip, port);
	printf("new connect with id=%d, ip=%s, port=%u;count of all is %zu\n", client->id, ip.c_str(), port, client_manager_.get_client_count());
}
bool ChatServer::on_message(int fd, const std::string& data) {
	ClientInfo* client = client_manager_.find_by_fd(fd);
	if (!client)
		return 0;
	client->rece_buf.append(data);
	while (1) {
		Protocal::Packet pkt;
		Protocal::UnpackStatus status = Protocal::unpack(client->rece_buf,pkt);
		if (status == Protocal::UnpackStatus::OK) {
			handle_packet(client, pkt);
			continue;
		}
		else if (status == Protocal::UnpackStatus::INCOMPLETE)
			break;
		else {
			perror("on_message error\n");
			return 0;
		}
	}
	return 1;

}
void ChatServer::on_disconnect(int fd) {
	ClientInfo* client = client_manager_.find_by_fd(fd);
	if (!client)
		return;
	bool was_logged_in = client->is_logged_in;
	if (client->is_logged_in) {
		broadcast(Protocal::MsgType::SYS_NOTICE, client->username + " 离开了群聊", fd);
		printf("client %s is logged out.\n", client->username.c_str());
	}
	else {
		printf("client id=%d disconnected before login.\n", client->id);
	}

	file_manager_.cleanup_unfinished_by_fd(fd);
	client_manager_.remove_client(fd);
	if (was_logged_in) 
		broadcast_user_list();
}

// 把不同消息的处理拆成小函数
void ChatServer::handle_packet(ClientInfo* client, const Protocal::Packet& pkt) {
	if (pkt.type == Protocal::MsgType::LOGIN_REQ) {
		handle_login(client, pkt.body);
		return;
	}
	if (!(client->is_logged_in)) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::SYS_NOTICE, "请登录！\n"));
		return;
	}
	//确认登录后的其他消息
	if (pkt.type == Protocal::MsgType::CHAT_TEXT)
		handle_chat(client, pkt.body);
	else if (pkt.type == Protocal::MsgType::FILE_UPLOAD_START)
		handle_file_upload_start(client, pkt.body);
	else if (pkt.type == Protocal::MsgType::FILE_UPLOAD_DATA)
		handle_file_upload_data(client, pkt.body);
	else if (pkt.type == Protocal::MsgType::FILE_UPLOAD_END)
		handle_file_upload_end(client, pkt.body);
	else if (pkt.type == Protocal::MsgType::FILE_DOWNLOAD_REQ)
		handle_file_download_req(client, pkt.body);
	else if (pkt.type == Protocal::MsgType::USER_LIST_REQ) {
		broadcast_user_list();
		fileList_for_justLogin(client);
	}
	else
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::SYS_NOTICE, "ERR:未知消息类型！\n"));

}
void ChatServer::handle_login(ClientInfo* client, const std::string& username) {
	if (client->is_logged_in) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::LOGIN_REP, "ERR:请勿重复登录"));
		return;
	}
	if (username.empty() || username.length() > 32 || username.find('|') != std::string::npos) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::LOGIN_REP, "ERR:用户名不能为空且不能超过32字节"));
		return;
	}
	if (client_manager_.is_username_used(username))
	{
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::LOGIN_REP, "ERR:用户名已被占用！\n"));
		return;
	}
	client->username = username;
	client->is_logged_in = 1;
	server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::LOGIN_REP, "OK!"+std::to_string(client->id)));
	broadcast(Protocal::MsgType::SYS_NOTICE, client->username + " 加入了群聊", client->fd);
	printf("client %s is logged in with id %d\n", client->username.c_str(), client->id);
	
}
void ChatServer::handle_chat(ClientInfo* client, const std::string& text) {
	printf("client %s send msg:%s\n", client->username.c_str(), text.c_str());
	std::string msg = "[" + client->username + "]" + text;
	broadcast(Protocal::MsgType::CHAT_TEXT, msg, client->fd);
}

// 给所有已登录用户广播一条消息（可排除 exclude_fd）
void ChatServer::broadcast(Protocal::MsgType type, const std::string& body,
	int exclude_fd) {
	std::string raw = Protocal::pack(type, body);
	std::vector<int> fds = client_manager_.get_logged_in_fds(exclude_fd);
	for (auto it:fds) {
		server_.send_data(it, raw);
	}
}

void ChatServer::handle_file_upload_start(ClientInfo* client, const std::string& body) {
	size_t pos = body.find('|');
	if (pos == std::string::npos) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "ERR:参数格式错误"));
		return;
	}
		
	std::string filename = body.substr(0, pos);
	std::string size_str = body.substr(pos + 1);
	if (size_str.empty() || size_str[0] < '0' || size_str[0] > '9') {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "ERR:文件大小格式错误"));
		return;
	}

	errno = 0;
	char* end = nullptr;
	//解析数字
	uint64_t file_size = strtoull(size_str.c_str(), &end, 10);
	// errno == ERANGE 表示数字超出 uint64_t 上限；*end != '\0' 表示后面还有非数字字符
	if (errno == ERANGE || end == size_str.c_str() || *end != '\0') {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "ERR:文件大小非法"));
		return;
	}

	std::string err_msg;
	uint32_t file_id = file_manager_.start_upload(client->fd, client->username, filename, file_size, err_msg);
	if (file_id == 0) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "ERR:" + err_msg));
		return;
	}

	server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "OK:" + std::to_string(file_id)));
	printf("client %s start upload '%s' (file_id=%u, size=%llu)\n",
		client->username.c_str(), filename.c_str(), file_id, (unsigned long long)file_size);

}
void ChatServer::handle_file_upload_data(ClientInfo* client, const std::string& body) {
	if(body.length()<4)
		return;
	uint32_t file_id = 0;
	memcpy(&file_id, body.data(), 4);
	file_id = ntohl(file_id);
	file_manager_.write_upload_chunk(file_id, client->fd, body.data() + 4, body.length() - 4);

}
void ChatServer::handle_file_upload_end(ClientInfo* client, const std::string& body) {
	if (body.empty() || body[0] < '0' || body[0] > '9') {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "ERR:file_id格式错误"));
		return;
	}

	errno = 0;
	char* end = nullptr;
	unsigned long val = strtoul(body.c_str(), &end, 10);
	// 检查是否溢出、是否为纯数字、且 file_id 在 uint32_t 有效范围（>= 1）
	if (errno == ERANGE || end == body.c_str() || *end != '\0' || val == 0 || val > UINT32_MAX) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "ERR:file_id非法"));
		return;
	}

	uint32_t file_id = (uint32_t)val;
	SharedFileInfo info;
	std::string err_msg;
	if (!file_manager_.finish_upload(file_id, client->fd, info, err_msg)) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_UPLOAD_ACK, "ERR:" + err_msg));
		return;
	}

	// 上传校验通过：向所有已登录用户广播新文件通知
	std::string offer = std::to_string(info.file_id) + "|" + info.sender + "|"
		+ info.filename + "|" + std::to_string(info.file_size);
	broadcast(Protocal::MsgType::FILE_OFFER, offer);
	printf("client %s finished upload '%s' (file_id=%u, size=%llu)\n",
		client->username.c_str(), info.filename.c_str(), info.file_id, (unsigned long long)info.file_size);
}
void ChatServer::handle_file_download_req(ClientInfo* client, const std::string& body) {
	// 1. 校验并解析 file_id（与 handle_file_upload_end 一致）
	if (body.empty() || body[0] < '0' || body[0] > '9') {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_DOWNLOAD_START, "ERR:file_id格式错误"));
		return;
	}

	errno = 0;
	char* end = nullptr;
	unsigned long val = strtoul(body.c_str(), &end, 10);
	if (errno == ERANGE || end == body.c_str() || *end != '\0' || val == 0 || val > UINT32_MAX) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_DOWNLOAD_START, "ERR:file_id非法"));
		return;
	}

	uint32_t file_id = (uint32_t)val;

	// 2. 查询已上传完成的文件记录
	const SharedFileInfo* info = file_manager_.find_completed_file(file_id);
	if (info == nullptr) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_DOWNLOAD_START, "ERR:文件不存在或尚未上传完成"));
		return;
	}

	// 3. 以二进制只读方式打开磁盘文件
	FILE* fp = fopen(info->save_path.c_str(), "rb");
	if (fp == nullptr) {
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_DOWNLOAD_START, "ERR:服务端打开文件失败"));
		return;
	}

	// 4. 先下发 FILE_DOWNLOAD_START："file_id|filename|file_size"
	std::string start_msg = std::to_string(info->file_id) + "|" + info->filename + "|" + std::to_string(info->file_size);
	if (!server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_DOWNLOAD_START, start_msg))) {
		fclose(fp);
		return;
	}

	// 5. 按 32KB 分片循环读取并下发 FILE_DOWNLOAD_DATA："[4B大端file_id][字节块]"
	uint32_t net_id = htonl(info->file_id);
	char buf[32 * 1024];
	while (true) {
		size_t n = fread(buf, 1, sizeof(buf), fp);
		if (n > 0) {
			std::string chunk;
			chunk.append((const char*)&net_id, 4);
			chunk.append(buf, n);
			if (!server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_DOWNLOAD_DATA, chunk))) {
				fclose(fp);
				return;
			}
		}
		if (n < sizeof(buf)) {
			if (ferror(fp)) {
				printf("fread error when sending file_id=%u\n", info->file_id);
				fclose(fp);
				return;
			}
			break;
		}
	}
	fclose(fp);

	// 6. 下发完毕，发送 FILE_DOWNLOAD_END："file_id"
	server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_DOWNLOAD_END, std::to_string(info->file_id)));
	printf("sent file '%s' (file_id=%u) to client %s\n",
		info->filename.c_str(), info->file_id, client->username.c_str());
}


void ChatServer::broadcast_user_list() {
	std::vector<std::string> usernames = client_manager_.get_logged_in_usernames();
	std::string usernames_str;
	for (int i = 0;i<usernames.size();i++) {
		if (i!=0) {
			usernames_str += "|";
		}
		usernames_str += usernames[i];
	}
	broadcast(Protocal::MsgType::USER_LIST_REP, usernames_str);
}
	
void ChatServer::fileList_for_justLogin(ClientInfo* client) {
	//补发群文件
	for (auto it : file_manager_.get_all_completed_files()) {
		std::string file_msg = std::to_string(it.file_id) + "|" + it.sender + "|" + it.filename + "|" + std::to_string(it.file_size);
		server_.send_data(client->fd, Protocal::pack(Protocal::MsgType::FILE_OFFER, file_msg));
	}
}