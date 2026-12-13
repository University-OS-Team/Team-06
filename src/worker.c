#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "protocol.h"
#include <sys/wait.h> // Add this at the top with your other includes

// This function takes the socket fd (to send output back) and the command string
void run_job(int fd, char *cmd) {
    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe failed");
        return;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork failed");
        return;
    }

    if (pid == 0) {
        // ================= CHILD PROCESS =================
        // 1. Create a new process group for this child
        setpgid(0, 0);

        // 2. Redirect stdout (1) to the pipe's write end
        dup2(pipefd[1], STDOUT_FILENO);
        
        // 3. Redirect stderr (2) to the same pipe's write end
        dup2(pipefd[1], STDERR_FILENO);

        // 4. Close the original pipe descriptors (they are duplicated now)
        close(pipefd[0]);
        close(pipefd[1]);

        // 5. Close the server socket so the child doesn't hold it open
        close(fd);

        // 6. Execute the command using /bin/sh -c
        execl("/bin/sh", "sh", "-c", cmd, NULL);

        // If execl fails:
        perror("execl failed");
        exit(1);
    } else {
        // ================= PARENT PROCESS =================
        // 1. Put the child in its own process group
        setpgid(pid, pid);

        // 2. Close the write end of the pipe (the parent only reads)
        close(pipefd[1]);

        // (Next card #29 will read from pipefd[0] and waitpid(pid, ...))
        // For now, we must close the read end so the next step can use it later.
        close(pipefd[0]); 
    }
}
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
