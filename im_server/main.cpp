#include <cstdio>
#include <cstdlib>
#include"chat_server.h"

int main(int argc,char* argv[])
{
    uint16_t port = 9875;
    if (argc > 1) {
        int input_port = atoi(argv[1]);
        if (input_port > 1000 && input_port < 65535)
            port = input_port;
    }

    ChatServer server;
    server.start(port);
    return 0;
}
