#include "platform/ps4/worker/client.h"
#include "platform/ps4/worker/remote.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
static int deferrals;
static int permit_wait(void){deferrals++;return 1;}
static void* delayed_reply(void* arg){
 int fd=*(int*)arg;unsigned char request[PBS_WORKER_REQUEST_SIZE];size_t done=0;
 while(done<sizeof request){ssize_t n=recv(fd,request+done,sizeof request-done,0);assert(n>0);done+=(size_t)n;}
 unsigned char reply[PBS_WORKER_REPLY_SIZE]={0};int64_t value=123456;memcpy(reply,&value,sizeof value);
 /* Partial reply before suspend: keep the received prefix, never resend CALL. */
 assert(send(fd,reply,3,0)==3);usleep(160000);
 assert(send(fd,reply+3,sizeof reply-3,0)==sizeof reply-3);
 char extra;assert(recv(fd,&extra,1,MSG_DONTWAIT)<0&&(errno==EAGAIN||errno==EWOULDBLOCK));
 close(fd);return NULL;
}
int main(void){
 int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
 pbs_worker_link link={.fd=pair[0],.listen_fd=-1,.defer_receive_timeout=permit_wait};pthread_t thread;
 assert(!pthread_create(&thread,NULL,delayed_reply,&pair[1]));int64_t result=0;uint64_t args[6]={0};
 assert(!pbs_worker_link_call(&link,1,args,&result,30));assert(result==123456&&!link.fatal&&deferrals>0);
 pthread_join(thread,NULL);pbs_worker_link_close(&link);
 /* An awake timeout remains fatal; do not loop/replay a call whose result is unknown. */
 assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));link=(pbs_worker_link){.fd=pair[0],.listen_fd=-1};
 assert(pbs_worker_link_call(&link,1,args,&result,30)<0&&link.fatal);close(pair[1]);pbs_worker_link_close(&link);
 /* EOF is never treated as suspension, even with a permissive policy. */
 assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));close(pair[1]);link=(pbs_worker_link){.fd=pair[0],.listen_fd=-1,.defer_receive_timeout=permit_wait};
 assert(pbs_worker_link_call(&link,1,args,&result,30)<0&&link.fatal);pbs_worker_link_close(&link);
 puts("Worker rest PASS: deferred timeout preserves partial reply, CALL never replayed, awake timeout/EOF remain fatal");
}
