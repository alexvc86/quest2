#include "../host/control/control.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t input[120];static uint64_t tick=100;static int error;
static uint64_t clockfn(void){return tick;}
static int32_t readfn(int32_t h,uint8_t *d){(void)h;if(!error&&d)memcpy(d,input,120);return error;}
static void baseline(void){memset(input,0,sizeof(input));for(int i=4;i<8;i++)input[i]=128;input[76]=1;for(int i=12;i<40;i++)input[i]=(uint8_t)i;input[80]=42;input[104]=1;}
int main(void){
 qd_shared s={0};s.magic=QD_MAGIC;s.original=(uintptr_t)readfn;s.clock_fn=(uintptr_t)clockfn;
 uint8_t output[120];baseline();s.heartbeat=1;assert(qd_stub(1,output,&s)==0);assert(!memcmp(input,output,120));
 *(uint32_t*)input=QD_COMBO;tick=200;s.heartbeat++;qd_stub(1,output,&s);assert(!s.active);
 tick+=700000;s.heartbeat++;qd_stub(1,output,&s);assert(s.active&&s.buttons==QD_COMBO&&*(uint32_t*)output==0);
 uint8_t frozen[28];memcpy(frozen,input+12,28);
 *(uint32_t*)input=0x20;input[4]=255;input[8]=255;memset(input+12,99,64);tick+=100;s.heartbeat++;
 qd_stub(1,output,&s);assert(*(uint32_t*)output==0&&output[4]==128&&output[8]==0);assert(!memcmp(output+12,frozen,28));for(int i=40;i<76;i++)assert(output[i]==0);assert(output[76]==1&&output[80]==42&&output[104]==1);
 qd_stub(2,output,&s);assert(!memcmp(output,input,120)); /* never capture another pad */
 error=-1;memset(output,0xab,120);assert(qd_stub(1,output,&s)==-1&&output[0]==0xab);error=0;
 tick+=1000000;qd_stub(1,output,&s);assert(!s.active&&!memcmp(input,output,120));
 assert(qd_stub(1,NULL,&s)==0);
 puts("Stub tests passed: transparent input, neutralization, motion freeze, metadata, pad isolation, errors, expiry");
}
