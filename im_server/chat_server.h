#pragma once
#include"tcp_server.h"
#include"client_manager.h"
#include"protocol.h"
#include"file_manager.h"
#include<cstdint>
#include<string>

// ChatServer 继承 TcpHandler，作为业务总控大厅把网络、协议、客户管理串起来
class ChatServer : public TcpHandler {
private:
	TcpServer server_;
	ClientManager client_manager_;
	FileManager file_manager_;

public:
	ChatServer();
	//启动服务器进入事件循环
	bool start(uint16_t port = 9875);
	//停止
	void stop();

	//重写继承的三个纯虚函数
	virtual void on_connect(int fd, const std::string& ip, uint16_t port) override;
	virtual bool on_message(int fd, const std::string& data) override;
	virtual void on_disconnect(int fd) override;

private:
	// 把不同消息的处理拆成小函数
	void handle_packet(ClientInfo* client, const Protocal::Packet& pkt);
	void handle_login(ClientInfo* client, const std::string& username);
	void handle_chat(ClientInfo* client, const std::string& text);

	// 给所有已登录用户广播一条消息（可排除 exclude_fd）
	void broadcast(Protocal::MsgType type, const std::string& body, int exclude_fd = -1);

	void handle_file_upload_start(ClientInfo* client, const std::string& body);
	void handle_file_upload_data(ClientInfo* client, const std::string& body);
	void handle_file_upload_end(ClientInfo* client, const std::string& body);
	void handle_file_download_req(ClientInfo* client, const std::string& body);

	void broadcast_user_list();
	void fileList_for_justLogin(ClientInfo* client);
};