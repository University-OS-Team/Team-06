#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "protocol.h"
#include <sys/wait.h> // Add this at the top with your other includes

// Track active jobs in worker
struct active_job {
    int job_id;
    pid_t pid;
};
struct active_job active_jobs[16];
int num_active_jobs = 0;
int why_cancel = 0;

void cancel_job(int job_id) {
    for (int i = 0; i < num_active_jobs; i++) {
        if (active_jobs[i].job_id == job_id) {
            why_cancel = 1;
            kill(-active_jobs[i].pid, SIGKILL);
            break;
        }
    }
}

// This function takes the socket fd (to send output back) and the command string
void run_job(int fd, int job_id, char *cmd) {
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

        // Register this job as active
        active_jobs[num_active_jobs].job_id = job_id;
        active_jobs[num_active_jobs].pid = pid;
        num_active_jobs++;

        // 2. Close the write end of the pipe (the parent only reads)
        close(pipefd[1]);

        // 3. Read the output from the pipe (Keep first 64KB)
        char output[65536] = {0}; 
        size_t total_read = 0;
        ssize_t bytes_read;
        char buffer[4096];
        
        while ((bytes_read = read(pipefd[0], buffer, sizeof(buffer))) > 0) {
            if (total_read < 65536) {
                size_t space_left = 65536 - total_read;
                size_t to_copy = (bytes_read < space_left) ? bytes_read : space_left;
                memcpy(output + total_read, buffer, to_copy);
                total_read += to_copy;
            }
        }
        
        close(pipefd[0]);

                // 4. Wait for the child and get exit status
        int status;
        int reason = 0; // 0 = normal, 1 = signaled, 2 = timeout
        
        // We use WNOHANG to check periodically for timeout
        int time_waited = 0;
        pid_t wait_result = 0;
        
        while (time_waited < 5) { // 5 seconds timeout
            wait_result = waitpid(pid, &status, WNOHANG);
            
            if (wait_result == pid) {
                break; // Child finished on its own
            } else if (wait_result == -1) {
                // Error
                break;
            }
            
            sleep(1); // Wait 1 second
            time_waited++;
        }
        
        if (time_waited >= 5 && wait_result == 0) {
            // Timeout occurred!
            reason = 2; // WHY_TIMEOUT
            
            // Kill the whole process group with SIGKILL
            kill(-pid, SIGKILL);
            
            // Wait for the killed process to clean up (prevent zombies)
            waitpid(pid, &status, 0); 
        } else if (WIFEXITED(status)) {
            reason = 0; // Normal exit
        } else if (WIFSIGNALED(status)) {
            reason = 1; // Killed by signal
        }

        // Now translate the "reason" into the final result message
        char result_msg[128];
        
        if (reason == 2) {
            sprintf(result_msg, "KILLED TIMEOUT");
        } else if (reason == 0) {
            int exit_code = WEXITSTATUS(status);
            sprintf(result_msg, "DONE %d", exit_code);
        } else if (reason == 1) {
            if (why_cancel == 1) {
                sprintf(result_msg, "CANCELLED");
            } else {
                int sig = WTERMSIG(status);
                sprintf(result_msg, "KILLED SIGNAL %d", sig);
            }
        }
        why_cancel = 0;

        // 5. Send the result to the server based on PROTOCOL
        // Format: RESULT <id> <status text> <len>\n<output bytes>
        char header[256];
        sprintf(header, "RESULT %d %s %zu\n", job_id, result_msg, total_read);
        
        send_all(fd, header, strlen(header));
        
        if (total_read > 0) {
            send_all(fd, output, total_read);
        }

        // Remove from active list  <-- ADD HERE
        for (int i = 0; i < num_active_jobs; i++) {
            if (active_jobs[i].job_id == job_id) {
                active_jobs[i] = active_jobs[num_active_jobs - 1];
                num_active_jobs--;
                break;
            }
        }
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
    
    // Main loop: listen for RUN or CANCEL
    while (1) {
        char line[512];
        int n = recv_line(fd, line, sizeof(line));
        if (n <= 0) break;

        if (strncmp(line, "RUN ", 4) == 0) {
            int id;
            char cmd[256];
            sscanf(line, "RUN %d %[^\n]", &id, cmd);
            run_job(fd, id, cmd);
        } else if (strncmp(line, "CANCEL ", 7) == 0) {
            int id;
            sscanf(line, "CANCEL %d", &id);
            cancel_job(id);
        }
    }

    close(fd);
    return 0;
}
