/* SPDX-License-Identifier: GPL-3.0-or-later
 * QuestDirect bridge capability check using ps5-gyroaim/PoorDS4 helpers.
 * No process writes, mappings, protection changes, or hooks.
 */
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <ps5/kernel.h>
#include "proc.h"
#include "kstuff.h"
static FILE *report;
void ga_log(const char *fmt, ...) {
    if (!report) return;
    va_list ap; va_start(ap, fmt); vfprintf(report, fmt, ap); va_end(ap);
    fputc('\n', report); fflush(report);
}
int main(void) {
    report = fopen("/data/questdirect-bridge-probe.txt", "w");
    if (!report) return 1;
    int result = 2;
    uint32_t fw = kernel_get_fw_version();
    ga_log("QuestDirect bridge probe 0.3.1 fw=0x%08x", fw);
    if (fw != 0x13600007u) { ga_log("STOP: firmware outside tested inspection scope"); goto done; }
    /* +7 prepares r10 from rcx; syscall follows at +10. Preserve both. */
    uint8_t bytes[16] = {0};
    if (kernel_proc_copyout(getpid(), (intptr_t)(uintptr_t)getpid, bytes, sizeof(bytes))) {
        ga_log("STOP: cannot inspect local getpid wrapper"); goto done;
    }
    ga_log("getpid wrapper bytes:");
    for (unsigned i=0; i<sizeof(bytes); i++) fprintf(report, "%02x", bytes[i]);
    fputc('\n',report); fflush(report);
    const uint8_t expected[] = {0x48,0xc7,0xc0,0x14,0,0,0,0x49,0x89,0xca,0x0f,0x05};
    if (memcmp(bytes, expected, sizeof(expected)) != 0) {
        ga_log("STOP: unexpected getpid wrapper; bridge not invoked"); goto done;
    }
    if (!ga_kstuff_available()) { ga_log("STOP: remote syscall bridge unavailable"); goto done; }
    ga_log("BRIDGE probe answered");
    ga_proc_t processes[GA_PROC_MAX];
    unsigned n = ga_proc_list(processes, GA_PROC_MAX), games = 0, passed = 0;
    const uint64_t args[6] = {0};
    for (unsigned i=0; i<n; i++) {
        ga_proc_t *p = &processes[i];
        if (strcmp(p->name,"eboot.bin") ||
            (strncmp(p->title_id,"PPSA",4) && strncmp(p->title_id,"CUSA",4))) continue;
        games++;
        int64_t actual = ga_kstuff_syscall(p->pid, SYS_getpid, args);
        ga_log("GAME title=%s pid=%d remote_getpid=%lld %s", p->title_id,
               p->pid, (long long)actual, actual == p->pid ? "PASS" : "FAIL");
        if (actual == p->pid) passed++;
    }
    ga_log("RESULT games=%u passed=%u; allocation and input interception remain untested", games, passed);
    result = games && games == passed ? 0 : 3;
done:
    ga_log("DONE result=%d; no process writes performed", result);
    fflush(report); fsync(fileno(report)); fclose(report);
    return result;
}
