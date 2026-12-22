#pragma once
#include<cstdint>
#include<string>
#include<sys/epoll.h>
#include<unordered_map>

//网络事件回调接口：由上层业务类继承并实现
class TcpHandler {
public:
	//新客户端建立连接时触发
	virtual void on_connect(int fd, const std::string& ip, uint16_t port) = 0;
	//收到客户端数据时触发，返回false表示上层要求断开该客户端
	virtual bool on_message(int fd, const std::string& data) = 0;
	//客户端断开时触发
	virtual void on_disconnect(int fd) = 0;

	//虚函数析构
	virtual ~TcpHandler() {};
};

class TcpServer {
private:
	static const int MAX_EPOLL_EVENTS = 64;

	int listen_fd = -1;
	int epfd = -1;
	bool running_ = false;
	TcpHandler* handler_ = nullptr;
	struct epoll_event events_[MAX_EPOLL_EVENTS];
	//为每个接收缓慢的客户端暂存还没发出去的字节
	std::unordered_map<int, std::string> send_buffers_;

public:
	TcpServer(TcpHandler* handler);
	~TcpServer();

	//创建socket，bind，listen，初始化eopll，打印本机ip和状态
	bool start(uint16_t port = 9875);

	//进入epoll_wait事件循环
	void run();

	//停止服务器并关闭监听套接字和epfd
	void stop(std::string str = "");

	//向指定客户端发送数据
	bool send_data(int fd, const std::string& data);

	//获取本机Ipv4地址（用于回显服务端本机地址）
	static std::string get_local_ip();


private:
	int set_nonblock(int fd);
	void handle_accept();
	void handle_read(int fd);
	void close_client(int fd);

	void handle_write(int fd);
};
