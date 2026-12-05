/* SPDX-License-Identifier: GPL-3.0-or-later
 * QuestDirect integrated control service. Uses ps5-gyroaim/PoorDS4 helpers.
 * First hardware validation is restricted to PPSA38500 on FW 13.60.
 */
#include "control.h"
#include "hook.h"
#include "proc.h"
#include "kstuff.h"
#include <ps5/kernel.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <errno.h>
#define PAGE 0x4000
static pthread_t worker;
static int started, stopping;
static FILE *logfile;
static pid_t game;
static intptr_t shared_addr,gateway,slot_addr;
static uint64_t original;
static uint32_t slot_prot;
static int hooked;
void ga_log(const char *fmt,...) {
 if(!logfile)return;
 va_list ap;va_start(ap,fmt);vfprintf(logfile,fmt,ap);va_end(ap);fputc('\n',logfile);fflush(logfile);
}
static uint64_t millis(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;}
static int write_checked(intptr_t addr,const void *data,size_t len){
 uint8_t check[256];const uint8_t *p=data;
 for(size_t off=0;off<len;off+=sizeof(check)){
  size_t n=len-off<sizeof(check)?len-off:sizeof(check);
  if(kernel_proc_copyin(game,p+off,addr+off,n)||kernel_proc_copyout(game,addr+off,check,n)||memcmp(check,p+off,n))return -1;
 }return 0;
}
typedef struct { uint32_t magic,version;int32_t pid;uint32_t protection;uint64_t slot,original,shared,gateway,code; } qd_record;
static int verify_bytes(intptr_t addr,const void *data,size_t len){
 uint8_t bytes[256];const uint8_t *p=data;
 for(size_t off=0;off<len;off+=sizeof(bytes)){
  size_t n=len-off<sizeof(bytes)?len-off:sizeof(bytes);
  if(kernel_proc_copyout(game,addr+off,bytes,n)||memcmp(bytes,p+off,n))return -1;
 }return 0;
}
static int replace_slot(uint64_t expected,uint64_t value){
 uint64_t current=0;intptr_t page=slot_addr&~(intptr_t)(PAGE-1);
 if(kernel_proc_copyout(game,slot_addr,&current,8)||current!=expected)return -1;
 if(ga_kstuff_mprotect(game,page,PAGE,PROT_READ|PROT_WRITE))return -1;
 int rc=write_checked(slot_addr,&value,8);
 if(ga_kstuff_mprotect(game,page,PAGE,slot_prot))rc=-1;
 return rc;
}
static void detach(void){
 if(!shared_addr)return;
 uint64_t current=0;
 if(kernel_proc_copyout(game,slot_addr,&current,8)||current!=(uint64_t)gateway){
  ga_log("RESTORE skipped: import no longer belongs to this installation");
  hooked=0;shared_addr=0;return;
 }
 uint32_t zero=0;
 /* Disable even if restoring the pointer later fails. Never free published code. */
 write_checked(shared_addr+offsetof(qd_shared,heartbeat),&zero,4);
 if(hooked){
  int rc=replace_slot(gateway,original);
  ga_log("RESTORE pid=%d result=%d; mapping retained until game exits",game,rc);
  if(rc)return;
 }
 hooked=0;shared_addr=0;
}
static int recover_previous(const ga_target_t *target){
 FILE *f=fopen("/data/questdirect-control-hook.bin","rb");if(!f)return 0;
 qd_record rec;int ok=fread(&rec,sizeof(rec),1,f)==1;fclose(f);
 if(!ok||rec.magic!=QD_MAGIC||rec.version!=1||rec.pid!=game)return 0;
 uint64_t current=0;
 if(kernel_proc_copyout(game,(intptr_t)rec.slot,&current,8)||current!=rec.gateway)return 0;
 size_t len=(uintptr_t)qd_stub_end-(uintptr_t)qd_stub;
 qd_shared header;
 if(rec.original!=(uint64_t)target->fn[GA_FN_READ_STATE]||rec.protection!=PROT_READ||
    rec.code%PAGE || rec.shared!=rec.code+PAGE || rec.gateway!=rec.code+PAGE-32 ||
    !len||len>PAGE-64||verify_bytes(rec.code,(void*)qd_stub,len)||
    kernel_proc_copyout(game,rec.shared,&header,sizeof(header))||header.magic!=QD_MAGIC||header.original!=rec.original){
  ga_log("REFUSED: previous hook cannot be verified; restart the game");return -1;
 }
 uint8_t gw[12]={0x48,0x8d,0x15,0,0,0,0,0xe9,0,0,0,0};
 int32_t lea=(int32_t)(rec.shared-(rec.gateway+7)),jmp=(int32_t)(rec.code-(rec.gateway+12));
 memcpy(gw+3,&lea,4);memcpy(gw+8,&jmp,4);
 if(verify_bytes(rec.gateway,gw,12)){ga_log("REFUSED: previous gateway mismatch");return -1;}
 shared_addr=rec.shared;gateway=rec.gateway;slot_addr=rec.slot;original=rec.original;slot_prot=rec.protection;hooked=1;
 detach();
 if(shared_addr){ga_log("REFUSED: previous hook restoration incomplete");return -1;}
 ga_log("Recovered and restored previous installation");return 0;
}
static int attach(void){
 ga_proc_t list[GA_PROC_MAX];unsigned n=ga_proc_list(list,GA_PROC_MAX);game=0;
 for(unsigned i=0;i<n;i++)if(!strcmp(list[i].name,"eboot.bin")&&!strcmp(list[i].title_id,"PPSA38500")){
  if(game){ga_log("REFUSED: multiple matching games");return -1;}game=list[i].pid;
 }
 if(!game)return -1;
 ga_target_t target;ga_slot_t slots[GA_MAX_SLOTS];ga_orphan_t orphan={0};
 if(ga_hook_inspect(game,&target)||recover_previous(&target))return -1;
 int count=ga_hook_find_slots(&target,slots,GA_MAX_SLOTS,&orphan),reads=0;ga_slot_t chosen={0};
 for(int i=0;i<count;i++)if(slots[i].kind<=GA_FN_READ_EXT){
  if(slots[i].kind!=GA_FN_READ_STATE){ga_log("REFUSED: unsupported read variant");return -1;}
  chosen=slots[i];reads++;
 }
 if(reads!=1||orphan.args){ga_log("REFUSED: expected exactly one original read-state import, found %d",reads);return -1;}
 uint32_t module=0;intptr_t clockfn=0;
 if(!kernel_dynlib_handle(game,"libkernel.sprx",&module))clockfn=kernel_dynlib_dlsym(game,module,"sceKernelGetProcessTime");
 if(clockfn<=0){ga_log("REFUSED: monotonic clock export missing");return -1;}
 if(chosen.protection!=PROT_READ){ga_log("REFUSED: unexpected slot protection %u",chosen.protection);return -1;}
 size_t len=(uintptr_t)qd_stub_end-(uintptr_t)qd_stub;
 if(!len||len>PAGE-64)return -1;
 intptr_t map=0;if(ga_kstuff_mmap(game,PAGE*2,&map))return -1;
 shared_addr=map+PAGE;gateway=map+PAGE-32;slot_addr=chosen.slot;slot_prot=chosen.protection;original=chosen.original;
 qd_shared init={0};init.magic=QD_MAGIC;init.original=original;init.clock_fn=clockfn;
 uint8_t gw[12]={0x48,0x8d,0x15,0,0,0,0,0xe9,0,0,0,0};
 int32_t lea=(int32_t)(shared_addr-(gateway+7)),jmp=(int32_t)(map-(gateway+12));
 memcpy(gw+3,&lea,4);memcpy(gw+8,&jmp,4);
 if(write_checked(map,(void*)qd_stub,len)||write_checked(gateway,gw,sizeof(gw))||write_checked(shared_addr,&init,sizeof(init))||ga_kstuff_mprotect(game,map,PAGE,PROT_READ|PROT_EXEC)){
  ga_kstuff_munmap(game,map,PAGE*2);shared_addr=0;return -1;
 }
 qd_record rec={QD_MAGIC,1,game,slot_prot,(uint64_t)slot_addr,original,(uint64_t)shared_addr,(uint64_t)gateway,(uint64_t)map};
 FILE *record=fopen("/data/questdirect-control-hook.bin","wb");
 int saved=0;if(record){saved=fwrite(&rec,sizeof(rec),1,record)==1; if(fflush(record)||fsync(fileno(record)))saved=0;fclose(record);}
 if(!saved){ga_log("REFUSED: recovery record not persisted");ga_kstuff_munmap(game,map,PAGE*2);shared_addr=0;return -1;}
 /* From this point code may be in flight, even if a copy/protection check fails. */
 hooked=1;
 if(replace_slot(original,gateway)){ga_log("INSTALL failed; attempting restore, retaining mapping");detach();return -1;}
 ga_log("ATTACHED title=PPSA38500 pid=%d slot=0x%lx clock=0x%lx",game,(long)slot_addr,(long)clockfn);
 return 0;
}
static int snapshot(qd_shared *s){
 for(int i=0;i<3;i++){
  uint32_t before=0,after=0;
  if(kernel_proc_copyout(game,shared_addr+offsetof(qd_shared,seq),&before,4)||before&1)continue;
  if(kernel_proc_copyout(game,shared_addr,s,sizeof(*s)))continue;
  if(kernel_proc_copyout(game,shared_addr+offsetof(qd_shared,seq),&after,4))continue;
  if(before==after && !(after&1) && s->magic==QD_MAGIC)return 0;
 }return -1;
}
static void *run(void *unused){
 (void)unused;logfile=fopen("/data/questdirect-control.txt","w");if(!logfile)return NULL;
 ga_log("QuestDirect control 0.2 integrated, UDP 7531; standard scePadReadState only");
 uint8_t wrapper[12],expected[]={0x48,0xc7,0xc0,0x14,0,0,0,0x49,0x89,0xca,0x0f,0x05};
 if(kernel_get_fw_version()!=0x13600007u || kernel_proc_copyout(getpid(),(intptr_t)(uintptr_t)getpid,wrapper,12)||memcmp(wrapper,expected,12)||!ga_kstuff_available()){
  ga_log("DISABLED: unsupported firmware or bridge");goto end;
 }
 int fd=socket(AF_INET,SOCK_DGRAM,0);if(fd<0)goto end;
 struct sockaddr_in addr={0};addr.sin_family=AF_INET;addr.sin_port=htons(7531);addr.sin_addr.s_addr=INADDR_ANY;
 struct timeval timeout={0,100000};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
 if(bind(fd,(void*)&addr,sizeof(addr))){ga_log("DISABLED: UDP bind failed");close(fd);goto end;}
 uint64_t retry_at=0,last_client=0,last_calls=0,last_sample=0,last_check=0;
 unsigned owner=0,last_seq=0,heartbeat=0,close_epoch=0,last_close=0;
 struct sockaddr_in peer={0};int attempted=0,last_active=0,installed_ok=0;
 while(!__atomic_load_n(&stopping,__ATOMIC_ACQUIRE)){
  uint64_t now=millis();
  if(!shared_addr && !attempted && now>=retry_at){
   retry_at=now+3000;
   ga_proc_t list[GA_PROC_MAX];unsigned n=ga_proc_list(list,GA_PROC_MAX);
   for(unsigned i=0;i<n;i++)if(!strcmp(list[i].name,"eboot.bin")&&!strcmp(list[i].title_id,"PPSA38500")){attempted=1;break;}
   if(attempted){installed_ok=attach()==0;if(!installed_ok)ga_log("Control unavailable; see refusal above. Capture remains available.");}
  }
  if(shared_addr && now-last_check>=1000){
   last_check=now;char title[GA_TITLE_ID_MAX]={0};
   if(ga_proc_title_id(game,title)||strcmp(title,"PPSA38500")){ga_log("Game exited/changed; abandoning stale addresses");shared_addr=0;hooked=0;break;}
   uint64_t current=0;
   if(kernel_proc_copyout(game,slot_addr,&current,8)||current!=(uint64_t)gateway){ga_log("Import changed; disabling control");detach();break;}
  }
  if(last_client && now-last_client>=500){
   uint32_t zero=0;if(shared_addr)write_checked(shared_addr+offsetof(qd_shared,heartbeat),&zero,4);
   owner=0;last_client=0;
  }
  char request[128];struct sockaddr_in from={0};socklen_t fromlen=sizeof(from);
  int n=recvfrom(fd,request,sizeof(request)-1,0,(void*)&from,&fromlen);if(n<=0)continue;request[n]=0;
  unsigned session=0,seq=0,closing=0;char extra;
  if(sscanf(request,"QD1 %u %u %u %c",&session,&seq,&closing,&extra)!=3||!session)continue;
  now=millis();
  if(owner && (owner!=session||from.sin_addr.s_addr!=peer.sin_addr.s_addr||from.sin_port!=peer.sin_port))continue;
  if(!owner){owner=session;peer=from;last_seq=seq-1;last_close=closing;close_epoch++;}
  if((int32_t)(seq-last_seq)<=0)continue;
  last_seq=seq;last_client=now;
  if(closing!=last_close){last_close=closing;close_epoch++;}
  unsigned active=0,buttons=0,attached=shared_addr!=0&&installed_ok;
  if(shared_addr){
   uint64_t current=0;
   if(kernel_proc_copyout(game,slot_addr,&current,8)||current!=(uint64_t)gateway){
    ga_log("Import identity lost before publish; control disabled");shared_addr=0;hooked=0;attached=0;
   }
  }
  if(shared_addr && installed_ok){
   heartbeat++;if(!heartbeat)heartbeat++;
   if(write_checked(shared_addr+offsetof(qd_shared,close_epoch),&close_epoch,4)||write_checked(shared_addr+offsetof(qd_shared,heartbeat),&heartbeat,4)){detach();attached=0;}
   qd_shared sample;
   if(shared_addr && !snapshot(&sample)){
    if(sample.calls!=last_calls){last_calls=sample.calls;last_sample=now;}
    if(now-last_sample<250 && sample.seen_heartbeat && sample.seen_close==close_epoch){active=sample.active;buttons=sample.buttons;}
   }
  }
  if((int)active!=last_active){ga_log("MENU active=%u buttons=0x%x",active,buttons);last_active=(int)active;}
  char response[128];int bytes=snprintf(response,sizeof(response),"QD1 %u %u %u %u %u",session,seq,active,buttons,attached);
  sendto(fd,response,bytes,0,(void*)&from,fromlen);
 }
 detach();close(fd);
end:
 ga_log("Control thread stopped");fclose(logfile);logfile=NULL;return NULL;
}
void qd_start(void){if(!started){stopping=0;if(!pthread_create(&worker,NULL,run,NULL))started=1;}}
void qd_stop(void){if(started){__atomic_store_n(&stopping,1,__ATOMIC_RELEASE);pthread_join(worker,NULL);started=0;}}
