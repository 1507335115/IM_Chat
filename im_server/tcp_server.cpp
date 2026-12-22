#include"tcp_server.h"
#include<sys/socket.h>
#include<sys/fcntl.h>
#include<arpa/inet.h>
#include<cstring>
#include<cstdio>
#include<unistd.h>
#include<cerrno>
#include<csignal>
#include<ifaddrs.h>

TcpServer::TcpServer(TcpHandler* handler) {
    handler_ = handler;
}

TcpServer::~TcpServer() { stop(); }

//创建socket，bind，listen，初始化eopll，打印本机ip和状态
bool TcpServer::start(uint16_t port) {
    signal(SIGPIPE, SIG_IGN);
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);

    listen_fd = socket(PF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        stop("server socket create error\n");
        return false;
    }

    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (bind(listen_fd, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        stop("bind error\n");
        return false;
    }

    if (listen(listen_fd, 5) < 0) {
        stop("listen error\n");
        return false;
    }
       
    //使监听操作非阻塞
    if (set_nonblock(listen_fd) < 0) {
        stop("set server_fd nonblock error");
        return false;
    }

    running_ = true;
        
    //epoll
    epfd = epoll_create1(0);
    if (epfd < 0) {
        stop("epoll creeate error\n");
        return false;
    }

    struct epoll_event ev;
    ev.data.fd = listen_fd;
    ev.events = EPOLLIN;//水平触发

    if (epoll_ctl(epfd, EPOLL_CTL_ADD, listen_fd, &ev) < 0) {
        stop("epoll_ctl error");
        return false;
    }     
    printf("Server started on %s:%u, waiting for connections...\n", get_local_ip().c_str(),port);
    return true;
}

//进入epoll_wait事件循环
void TcpServer::run() {
    //处理epoll事件
    while (running_) {
        int ep_ev_cnt = epoll_wait(epfd, events_, MAX_EPOLL_EVENTS, -1);
        if (ep_ev_cnt < 0) {
            if (errno == EINTR)
                continue;//信号被打断重试
            perror("epoll_wait error");
            break;
        }

        for (int i = 0;i < ep_ev_cnt;i++) {
            int cur_fd = events_[i].data.fd;

            //处理连接请求
            if (cur_fd == listen_fd) {
                handle_accept();
            }
            else {
                if (events_[i].events & (EPOLLERR | EPOLLHUP)) {
                    close_client(cur_fd);
                    continue;
                }
                if (events_[i].events & EPOLLIN )
                    handle_read(cur_fd);
                if (events_[i].events & EPOLLOUT)
                    handle_write(cur_fd);
            }
        }
    }
}

//停止服务器并关闭监听套接字和epfd
void TcpServer::stop(std::string str) {
    running_ = false;
    if (!str.empty())
        perror(str.c_str());
    if (listen_fd >= 0) {
        close(listen_fd);
        listen_fd = -1;
    }
    if (epfd >= 0) {
        close(epfd);
        epfd = -1;
    }
    send_buffers_.clear();
}

//向指定客户端发送数据
bool TcpServer::send_data(int fd, const std::string& data) {
    if (fd < 0)
        return false;
    if (data.empty())
        return true;
    //没发完，不直接write，先追加
    auto it = send_buffers_.find(fd);
    if (it != send_buffers_.end() && !it->second.empty()) {
        it->second.append(data);
        return true;
    }
    else {
        size_t total_sent = 0;
        while (total_sent < data.length()) {
            ssize_t n = write(fd, data.data() + total_sent, data.length() - total_sent);
            if (n > 0) {
                total_sent += n;
            }
            else if (n < 0 && errno == EINTR) {
                continue; // 被系统信号打断，重发这一次
            }
            else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                // 对方接收太慢导致内核发送缓冲暂时满（后续传大文件时再扩展发送队列 + EPOLLOUT）
                send_buffers_[fd].append(data.substr(total_sent));
                struct epoll_event ev;
                ev.data.fd = fd;
                ev.events = EPOLLIN|EPOLLOUT;

                if (epoll_ctl(epfd, EPOLL_CTL_MOD, fd, &ev) < 0) {
                    perror("Epoll_ctl mod to IN|OUT error\n");
                    send_buffers_.erase(fd);
                    return false;
                }
                return true;
            }
            else {
                return false;
            }
        }

        return true;
    }


}


void TcpServer::handle_write(int fd) {
    auto it = send_buffers_.find(fd);
    if (it == send_buffers_.end())
        return;
    if (it->second.empty()) {
        send_buffers_.erase(it);
        struct epoll_event ev;
        ev.data.fd = fd;
        ev.events = EPOLLIN;
        epoll_ctl(epfd, EPOLL_CTL_MOD, fd, &ev);
        return;
    }
    else{
        std::string& buf = it->second;
        size_t total_sent = 0;
        while (total_sent < buf.length()) {
            ssize_t n = write(fd, buf.data() + total_sent, buf.length()-total_sent);
            if (n > 0)
                total_sent += n;
            else if (n < 0 && errno == EINTR)
                continue;
            else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                //又满了
                buf.erase(0, total_sent);
                return;
            }
            else {//发生错误
                close_client(fd);
                return;
            }
        }
        send_buffers_.erase(it);
        struct epoll_event ev;
        ev.data.fd = fd;
        ev.events = EPOLLIN;
        epoll_ctl(epfd, EPOLL_CTL_MOD, fd, &ev);
    }
}


//获取本机Ipv4地址（用于回显服务端本机地址）
std::string TcpServer::get_local_ip() {
    struct ifaddrs* ifaddr = nullptr;
    if (getifaddrs(&ifaddr) == -1) {
        return "127.0.0.1";
    }

    std::string local_ip = "127.0.0.1";
    for (struct ifaddrs* ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next) {
        // 有些虚拟网卡没有地址指针，必须判空，否则下面访问 sa_family 会崩溃
        if (ifa->ifa_addr == nullptr)
            continue;

        // 只找 IPv4 地址
        if (ifa->ifa_addr->sa_family == AF_INET) {
            struct sockaddr_in* addr = (struct sockaddr_in*)ifa->ifa_addr;
            char ip_buf[INET_ADDRSTRLEN] = { 0 };
            inet_ntop(AF_INET, &addr->sin_addr, ip_buf, sizeof(ip_buf));

            // 跳过 127.0.0.1，优先拿真实网卡 / WSL2 的 IP
            if (std::string(ip_buf) != "127.0.0.1") {
                local_ip = ip_buf;
                break;
            }
        }
    }

    freeifaddrs(ifaddr); // 释放 getifaddrs 内部申请的内存
    return local_ip;
}

int TcpServer::set_nonblock(int fd) {
    int flags = fcntl(fd, F_GETFL);
    if (flags == -1)
        return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

void TcpServer::handle_accept() {
    while (running_) {
        struct sockaddr_in client_addr;
        socklen_t client_size = sizeof(client_addr);
        int client_socket_fd = accept(listen_fd, (sockaddr*)&client_addr, &client_size);
        if (client_socket_fd < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            fputs("accept error\n", stderr);
            break;
        }
        set_nonblock(client_socket_fd); // 新增：客户端 fd 也要非阻塞
        struct epoll_event ev;
        ev.data.fd = client_socket_fd;
        ev.events = EPOLLIN;
        if (epoll_ctl(epfd, EPOLL_CTL_ADD, client_socket_fd, &ev) < 0) {
            perror("add client to epoll error");
            close(client_socket_fd);
            continue;
        }

        char ip_buf[INET_ADDRSTRLEN] = { 0 };
        inet_ntop(AF_INET, &client_addr.sin_addr, ip_buf, sizeof(ip_buf));
        uint16_t client_port = ntohs(client_addr.sin_port);
        if (handler_) {
            handler_->on_connect(client_socket_fd, std::string(ip_buf), client_port);
        }
    }
}

void TcpServer::handle_read(int fd) {
    std::string data;
    char buf[4096];
    bool closed = false;

    while (1) {
        ssize_t read_cnt = read(fd, buf, sizeof(buf));
        if (read_cnt > 0) {
            data.append(buf, read_cnt);
        }
        else if (read_cnt == 0) {
            closed = true;
            break;
        }
        else {
            if (errno == EINTR)
                continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                break;
            closed = true;
            break;
        }
    }

    if (!data.empty() && handler_) {
        if (!handler_->on_message(fd, data)) {
            closed = true;
        }
    }
    if (closed) {
        close_client(fd);
    }
}

void TcpServer::close_client(int fd) {

    if (fd < 0)
        return;
    epoll_ctl(epfd, EPOLL_CTL_DEL, fd, nullptr);
    close(fd);
    if (handler_)
        handler_->on_disconnect(fd);
    send_buffers_.erase(fd);
}


