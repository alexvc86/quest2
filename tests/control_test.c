#include "../host/control/control.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 qd_shared s={0};
 assert(!qd_step(&s,QD_COMBO,0,1,0,0));
 assert(!qd_step(&s,QD_COMBO,0,100,1,0)); /* must release before arming */
 assert(!qd_step(&s,0,1,200,2,0));
 assert(!qd_step(&s,QD_COMBO,0,300,3,0));
 assert(!qd_step(&s,QD_COMBO,0,700299,4,0));
 assert(qd_step(&s,QD_COMBO,0,700300,5,0)&&s.active);
 assert(qd_step(&s,0x20,0,800000,6,0));
 assert(qd_step(&s,0x2000,0,900000,7,1)&&!s.active&&s.draining);
 assert(!qd_step(&s,0,1,900100,8,1)&&!s.draining);
 assert(!qd_step(&s,0,1,900200,9,1));
 assert(!qd_step(&s,QD_COMBO,0,900300,10,1));
 assert(qd_step(&s,QD_COMBO,0,1600300,11,1));
 assert(!qd_step(&s,0x20,0,2600300,11,1)&&!s.active); /* dead service */
 assert(!qd_step(&s,QD_COMBO,0,2600400,12,1)); /* cannot reopen until release */
 assert(!qd_step(&s,0,1,2600500,13,1));
 assert(!qd_step(&s,QD_COMBO,0,2600600,14,1));
 assert(qd_step(&s,QD_COMBO,0,3300600,15,1));
 assert(!qd_step(&s,0x20,0,3300700,0,1)); /* disconnected */
 s=(qd_shared){0};qd_step(&s,0,1,100,1,0);qd_step(&s,QD_COMBO,0,200,2,0);
 assert(qd_step(&s,QD_COMBO,0,700200,3,0));
 assert(qd_step(&s,0x2000,0,800000,4,1));
 assert(!qd_step(&s,0x2000,0,1800000,5,1)); /* bounded close drain */
 s=(qd_shared){0};qd_step(&s,0,1,100,1,0);qd_step(&s,QD_COMBO,0,200,2,0);
 assert(qd_step(&s,QD_COMBO,0,700200,3,0));
 assert(!qd_step(&s,0,1,50,3,0)); /* clock regression fails open */
 puts("Control tests passed: hold, arming, close drain, timeout, disconnect, clock regression");
}
