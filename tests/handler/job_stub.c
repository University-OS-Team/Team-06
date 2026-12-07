/* TEST ONLY: a fake job manager so the handler can be tested alone. */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "job_api.h"
struct fj { char id[32]; char cmd[4100]; int st; };  /* 0 queued, 1 done, 2 cancelled */
static struct fj tab[5000]; static int n = 0;
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
int submit_job(const char *cmd, int t, int p, char *id, size_t sz){
    (void)t;(void)p; pthread_mutex_lock(&lk);
    snprintf(tab[n].id,32,"T06-%d",n+1); strncpy(tab[n].cmd,cmd,4099); tab[n].st=0;
    snprintf(id,sz,"%s",tab[n].id); n++; pthread_mutex_unlock(&lk); return 0; }
static struct fj *find(const char *id){ for(int i=0;i<n;i++) if(!strcmp(tab[i].id,id)) return &tab[i]; return NULL; }
int job_status(const char *id, char *line, size_t sz){
    pthread_mutex_lock(&lk); struct fj *j=find(id);
    if(!j){pthread_mutex_unlock(&lk);return -1;}
    snprintf(line,sz,"%s %s",j->id,j->st==0?"QUEUED":j->st==1?"DONE 0":"CANCELLED");
    pthread_mutex_unlock(&lk); return 0; }
int job_cancel(const char *id){
    pthread_mutex_lock(&lk); struct fj *j=find(id); int r;
    if(!j) r=-1; else if(j->st==0){j->st=2;r=0;} else r=(j->st==2)?0:1;
    pthread_mutex_unlock(&lk); return r; }
int job_output(const char *id, char **d, size_t *l){
    pthread_mutex_lock(&lk); struct fj *j=find(id); int r;
    if(!j) r=-1; else if(j->st==0) r=1; else {
        if(j->st==2){*d=NULL;*l=0;} else {*l=strlen(j->cmd)+1; *d=malloc(*l); memcpy(*d,j->cmd,*l-1); (*d)[*l-1]='\n';} r=0; }
    pthread_mutex_unlock(&lk); return r; }
void scheduler_dispatch(void){   /* finish every queued job except "sleep ..." */
    pthread_mutex_lock(&lk);
    for(int i=0;i<n;i++) if(tab[i].st==0 && strncmp(tab[i].cmd,"sleep",5)) tab[i].st=1;
    pthread_mutex_unlock(&lk); }
