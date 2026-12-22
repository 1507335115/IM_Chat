#include"client_manager.h"
#include<utility>

ClientInfo* ClientManager::add_client(int fd, const std::string& ip, uint16_t port) {
	ClientInfo new_client;
	new_client.fd = fd;
	new_client.ip = ip;
	new_client.port = port;
	new_client.id = next_id;
	next_id++;
	auto res = all_clients.emplace(fd, std::move(new_client));
	return &(res.first->second);
}

void ClientManager::remove_client(int fd) {
	auto it = all_clients.find(fd);
	if (it == all_clients.end())
		return;
	else {
		all_clients.erase(it);
		return;
	}

}

bool ClientManager::is_username_used(const std::string& username) const {
	for (auto it = all_clients.begin();it != all_clients.end();it++) {
		if (it->second.is_logged_in && username == it->second.username)
			return 1;
	}
	return 0;
}

//获取所有登录的客户fd表，用于广播，排除自己的fd
std::vector<int> ClientManager::get_logged_in_fds(int exclude_fd) const {
	std::vector<int> logged_clients;
	for (auto it = all_clients.begin();it != all_clients.end();it++) {
		if (it->first != exclude_fd && it->second.is_logged_in)
			logged_clients.push_back(it->first);
	}
	return logged_clients;
}

size_t ClientManager::get_client_count() const {
	return all_clients.size();
}

ClientInfo* ClientManager::find_by_fd(int fd) {
	auto res = all_clients.find(fd);
	if (res != all_clients.end())
		return &(res->second);
	return nullptr;
}

std::vector<std::string> ClientManager::get_logged_in_usernames()const {
	std::vector<std::string> usernames;

	for (auto it : all_clients) {
		if (it.second.is_logged_in)
			usernames.push_back(it.second.username);
	}

	return usernames;
}