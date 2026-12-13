#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "protocol.h"

int main(int argc, char *argv[]) {
    if (argc < 3) {
        printf("Usage: ./worker <host> <port> [K]\n");
        return 1;
    }

    char *host = argv[1];
    int port = atoi(argv[2]);
    int k = 1;
    
    if (argc == 4) {
        k = atoi(argv[3]);
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    inet_pton(AF_INET, host, &server_addr.sin_addr);

    if (connect(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Connection failed");
        return 1;
    }

    // Box 1: Prints exactly
    printf("worker: connected to %s:%d, K=%d\n", host, port, k);

    // Box 2: Sends HELLO K
    char msg[64];
    sprintf(msg, "HELLO %d\n", k);
    send_all(fd, msg, strlen(msg));

    // Box 3: Uses recv_line from protocol.c
    char response[256];
    recv_line(fd, response, sizeof(response));
    
    close(fd);
    return 0;
}
