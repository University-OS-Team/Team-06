#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "protocol.h"

int main(int argc, char *argv[]) {
    // 1. Check if the user gave us <host> and <port>
    if (argc < 3) {
        printf("Usage: ./worker <host> <port> [K]\n");
        return 1;
    }

    // 2. Read the arguments
    char *host = argv[1];
    int port = atoi(argv[2]);
    int k = 1; // Default K is 1 if not provided
    
    if (argc == 4) {
        k = atoi(argv[3]);
    }

    // 3. Create the socket
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("Socket failed");
        return 1;
    }

    // 4. Set up the server address
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    inet_pton(AF_INET, host, &server_addr.sin_addr);

    // 5. Connect to the server
    if (connect(fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Connection failed");
        return 1;
    }

    // 6. Print the exact message required by the checklist
    printf("worker: connected to %s:%d, K=%d\n", host, port, k);

    // 7. Send HELLO K
    char msg[64];
    sprintf(msg, "HELLO %d\n", k);
    
    // Use Munisa's send_all function
    send_all(fd, msg, strlen(msg));

    // We will add the rest of the worker logic in the next card!
    
    close(fd);
    return 0;
}
