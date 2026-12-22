#pragma once
#include<cstdint>
#include<string>
#include<unordered_map>
#include<vector>

//单个客户端的信息
struct ClientInfo {
	int fd = -1;
	int id = 0;  //服务器内部对客户的唯一编号
	std::string ip;  //客户端ip
	uint16_t port = 0;  //客户端端口
	std::string username;  //登陆后的用户名
	bool is_logged_in = 0; //是否已登陆
	std::string rece_buf; //每个客户端自己的缓冲区
};

class ClientManager {
private:
	std::unordered_map<int, ClientInfo> all_clients;
	int next_id = 1;

public:
	ClientInfo* add_client(int fd, const std::string& ip, uint16_t port);

	void remove_client(int fd);

	bool is_username_used(const std::string& username) const;

	//获取所有登录的客户fd表，用于狂波，排除自己的fd
	std::vector<int> get_logged_in_fds(int exclude_fd = -1) const;

	size_t get_client_count() const;

	ClientInfo* find_by_fd(int fd);
	std::vector<std::string> get_logged_in_usernames() const;
};