/* TEST ONLY: accept loop, one detached thread per connection (like Behruz's). */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include "client_handler.h"
#include "protocol.h"
static void *conn(void *a){
    int fd=(int)(long)a; char line[MAX_LINE];
    if (recv_line(fd,line,sizeof line)==1) handle_client(fd,line);
    /* 0 = clean close, -1 = broken line: no job, just close */
    close(fd); return NULL; }
int main(int argc,char**argv){
    int L=socket(AF_INET,SOCK_STREAM,0), y=1; struct sockaddr_in a={0};
    setsockopt(L,SOL_SOCKET,SO_REUSEADDR,&y,sizeof y);
    a.sin_family=AF_INET; a.sin_addr.s_addr=htonl(INADDR_ANY); a.sin_port=htons(atoi(argv[1]));
    if(bind(L,(void*)&a,sizeof a)||listen(L,16)){perror("bind");return 1;}
    for(;;){ int c=accept(L,NULL,NULL); pthread_t t;
        pthread_create(&t,NULL,conn,(void*)(long)c); pthread_detach(t);} }
