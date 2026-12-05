/* SPDX-License-Identifier: GPL-3.0-or-later
 * QuestDirect read-only import inspection; uses ps5-gyroaim hook/proc helpers.
 * Does not patch, stop, or inject into any process.
 */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <ps5/kernel.h>
#include "hook.h"
#include "proc.h"
static FILE *report;
void ga_log(const char *fmt,...) { if(!report)return; va_list ap;va_start(ap,fmt);vfprintf(report,fmt,ap);va_end(ap);fputc('\n',report);fflush(report); }
int main(void) {
 report=fopen("/data/questdirect-slots-probe.txt","w");if(!report)return 1;
 ga_log("QuestDirect slots probe 0.2 READ ONLY fw=0x%08x",kernel_get_fw_version());
 ga_proc_t processes[GA_PROC_MAX];unsigned n=ga_proc_list(processes,GA_PROC_MAX),games=0;
 for(unsigned i=0;i<n;i++) {
  ga_proc_t *p=&processes[i];
  if(strncmp(p->title_id,"PPSA",4)&&strncmp(p->title_id,"CUSA",4))continue;
  if(strcmp(p->name,"eboot.bin"))continue;
  games++;ga_log("GAME pid=%d title=%s name=%s",p->pid,p->title_id,p->name);
  ga_target_t target; if(ga_hook_inspect(p->pid,&target)){ga_log("INSPECT FAILED");continue;}
  ga_slot_t slots[GA_MAX_SLOTS];ga_hook_verbose=1;
  int count=ga_hook_find_slots(&target,slots,GA_MAX_SLOTS,NULL);
  ga_log("RESULT slots=%d",count);
  for(int j=0;j<count;j++)ga_log("IMPORT %s address=0x%lx original=0x%lx protection=%u",ga_fn_names[slots[j].kind],(long)slots[j].slot,(long)slots[j].original,slots[j].protection);
 }
 ga_log("DONE games=%u; no process writes performed",games);
 fsync(fileno(report));fclose(report);return 0;
}
