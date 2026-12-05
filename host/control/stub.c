/* SPDX-License-Identifier: GPL-3.0-or-later
 * 120-byte standard ScePadData layout documented by ps5-gyroaim (GPL-3.0-or-later).
 * Only scePadReadState is supported. No external code/data references in copied section.
 */
#include "control.h"
#define STUB __attribute__((section(".text.qdstub"),noinline,used))
QD_INLINE void neutralize(uint8_t *d,const qd_shared *s) {
 for(unsigned i=0;i<4;i++)d[i]=0;
 for(unsigned i=4;i<8;i++)d[i]=128;
 d[8]=d[9]=0;
 /* Freeze orientation/acceleration, zero angular velocity and touch input.
    Keep connection state, timestamp and opaque extension metadata intact. */
 for(unsigned i=0;i<28;i++)d[12+i]=s->frozen_motion[i];
 for(unsigned i=40;i<76;i++)d[i]=0;
}
STUB int32_t qd_stub(int32_t handle,uint8_t *data,qd_shared *s) {
 int32_t r=((int32_t(*)(int32_t,uint8_t*))(uintptr_t)s->original)(handle,data);
 if(r || !data || s->magic!=QD_MAGIC)return r;
 uint64_t now=((uint64_t(*)(void))(uintptr_t)s->clock_fn)();
 uint32_t expected=0;
 if(!__atomic_compare_exchange_n(&s->lock,&expected,1,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED)){
  if(handle==s->handle && (s->active||s->draining) && now>=s->heartbeat_at && now-s->heartbeat_at<QD_LEASE_US)neutralize(data,s);
  return r;
 }
 __atomic_add_fetch(&s->seq,1,__ATOMIC_SEQ_CST);
 uint32_t buttons=*(uint32_t*)data;
 int connected=*(int32_t*)(data+76)!=0;
 int neutral=buttons==0 && data[8]<8 && data[9]<8;
 for(unsigned i=4;i<8;i++)if(data[i]<112 || data[i]>144)neutral=0;
 if(!s->handle && connected)s->handle=handle;
 if(handle==s->handle){
  int was=s->active||s->draining;
  s->buttons=buttons;s->calls++;
  int block=qd_step(s,buttons,neutral,now,connected?__atomic_load_n(&s->heartbeat,__ATOMIC_ACQUIRE):0,__atomic_load_n(&s->close_epoch,__ATOMIC_ACQUIRE));
  if(block && !was)for(unsigned i=0;i<28;i++)s->frozen_motion[i]=data[12+i];
  if(block)neutralize(data,s);
  if(!connected)s->handle=0;
 }
 __atomic_add_fetch(&s->seq,1,__ATOMIC_SEQ_CST);
 __atomic_store_n(&s->lock,0,__ATOMIC_RELEASE);
 return r;
}
STUB void qd_stub_end(void) {}
