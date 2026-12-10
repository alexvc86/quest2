#include "../upstream/PBS-Payload/payload/src/platform/ps5/rest_policy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 pbs_rest_policy p={0};
 assert(pbs_rest_observe(&p,1000,0));
 assert(!pbs_rest_observe(&p,300,100));
 assert(!pbs_rest_observe(&p,500,200));
 assert(!pbs_rest_observe(&p,0,500000));
 assert(!pbs_rest_observe(&p,-1,900000));
 assert(!pbs_rest_observe(&p,1000,1000000));
 assert(!pbs_rest_observe(&p,1000,1009999));
 assert(pbs_rest_observe(&p,1000,1010000));
 assert(!pbs_rest_observe(&p,200,1010001));
 assert(!pbs_rest_observe(&p,1000,1020000));
 assert(!pbs_rest_observe(&p,300,1029000));
 assert(!pbs_rest_observe(&p,1000,1030000));
 assert(!pbs_rest_observe(&p,0,1039000));
 assert(!pbs_rest_observe(&p,1000,1040000));
 assert(pbs_rest_observe(&p,1000,1050000));
 pbs_recovery_policy r={0};
 assert(pbs_recovery_delay(&r,1000,1)==2000);
 assert(pbs_recovery_delay(&r,5000,1)==4000);
 assert(pbs_recovery_delay(&r,10000,1)==8000);
 assert(pbs_recovery_delay(&r,20000,1)==10000);
 assert(pbs_recovery_delay(&r,90000,1)==2000);
 assert(pbs_recovery_delay(&r,95000,0)==10000);
 assert(pbs_recovery_delay(&r,100000,1)==10000);
 puts("Rest policy PASS: no reopen in suspend, explicit stable wake, empty/error observations, repeated suspend");
}
