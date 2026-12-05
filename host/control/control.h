/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>
#include <stddef.h>
#define QD_MAGIC 0x51444332u
#define QD_HOLD_US 700000u
#define QD_LEASE_US 1000000u
#define QD_COMBO 0xc08u
#define QD_INLINE static __attribute__((always_inline)) inline
/* Service owns heartbeat and close_epoch only. All other mutable fields are stub-owned. */
typedef struct {
 uint64_t original, clock_fn;
 uint32_t magic, heartbeat, close_epoch;
 uint32_t lock, seq, seen_heartbeat, seen_close, active, draining, armed, buttons;
 int32_t handle;
 uint64_t heartbeat_at, combo_at, drain_at, calls;
 uint8_t frozen_motion[28];
} qd_shared;
QD_INLINE int qd_step(qd_shared *s,uint32_t buttons,int neutral,uint64_t now,uint32_t heartbeat,uint32_t close_epoch) {
 if(heartbeat!=s->seen_heartbeat){s->seen_heartbeat=heartbeat;s->heartbeat_at=now;}
 if(!heartbeat || now<s->heartbeat_at || now-s->heartbeat_at>=QD_LEASE_US){
  s->active=0;s->draining=0;s->armed=0;s->combo_at=0;s->seen_close=close_epoch;return 0;
 }
 if(close_epoch!=s->seen_close){s->seen_close=close_epoch;if(s->active){s->active=0;s->draining=1;s->drain_at=now;}s->armed=0;s->combo_at=0;}
 if(s->draining){if(neutral || now<s->drain_at || now-s->drain_at>=QD_LEASE_US)s->draining=0;return s->draining;}
 if(s->active)return 1;
 if(neutral)s->armed=1;
 if(s->armed && (buttons&QD_COMBO)==QD_COMBO){
  if(!s->combo_at)s->combo_at=now;
  if(now>=s->combo_at && now-s->combo_at>=QD_HOLD_US){s->active=1;s->armed=0;s->combo_at=0;return 1;}
 }else s->combo_at=0;
 return 0;
}
void qd_start(void);
void qd_stop(void);
int32_t qd_stub(int32_t handle,uint8_t *data,qd_shared *s);
void qd_stub_end(void);
