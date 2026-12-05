/* QuestDirect: read-only controller API inspection, no hooks or input changes. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <unistd.h>
#include <ps5/kernel.h>
int main(void) {
 FILE *f=fopen("/data/questdirect-control-probe.txt","w");if(!f)return 1;
 fprintf(f,"QuestDirect read-only input probe fw=0x%08x\n",kernel_get_fw_version());
 int mib[4]={CTL_KERN,KERN_PROC,KERN_PROC_PROC,0};size_t len=0;
 if(sysctl(mib,4,NULL,&len,NULL,0)||!len){fclose(f);return 2;}
 len+=len/8+4096;uint8_t *buf=malloc(len);if(!buf){fclose(f);return 3;}
 if(sysctl(mib,4,buf,&len,NULL,0)){free(buf);fclose(f);return 4;}
 const char *names[]={"scePadReadState","scePadRead","scePadReadStateExt","scePadReadExt","scePadSetForceIntercepted","scePadSetProcessFocus","scePadSetProcessPrivilege","scePadOpen","scePadGetHandle"};
 for(uint8_t *p=buf;p+sizeof(struct kinfo_proc)<=buf+len;){
  struct kinfo_proc *ki=(void*)p;int size=ki->ki_structsize;if(size<(int)sizeof(*ki)||p+size>buf+len)break;
  uint32_t handle=0;
  if(ki->ki_pid>0&&kernel_dynlib_handle(ki->ki_pid,"libScePad.sprx",&handle)==0){
   fprintf(f,"PROCESS pid=%d name=%s module=%u\n",ki->ki_pid,ki->ki_comm,handle);
   for(unsigned j=0;j<sizeof(names)/sizeof(names[0]);j++){
    intptr_t address=kernel_dynlib_dlsym(ki->ki_pid,handle,names[j]);
    fprintf(f,"EXPORT %s address=0x%lx",names[j],(long)address);
    uint8_t bytes[192]={0};
    if(address>0&&kernel_proc_copyout(ki->ki_pid,address,bytes,sizeof(bytes))==0){fprintf(f," bytes=");for(unsigned k=0;k<sizeof(bytes);k++)fprintf(f,"%02x",bytes[k]);}
    fprintf(f,"\n");
   }
  }
  p+=size;
 }
 free(buf);fflush(f);fsync(fileno(f));fclose(f);return 0;
}
