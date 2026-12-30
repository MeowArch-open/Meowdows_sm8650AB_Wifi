#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef int BOOLEAN, NTSTATUS;
typedef uint32_t ULONG,*PULONG;
#include "report.h"
#define MAXULONG UINT32_MAX
enum { STATUS_SUCCESS, STATUS_DEVICE_NOT_READY, STATUS_INVALID_PARAMETER, STATUS_DEVICE_DATA_ERROR };
static ULONG regs[64], writes,ignore;
static ULONG READ_REGISTER_ULONG(PULONG p){
 assert(p>=regs && p<regs+64 && p!=regs+0x18/4);
 return *p;
}
static void WRITE_REGISTER_ULONG(PULONG p, ULONG v){
 assert(p==regs+11 || p==regs+3 || p==regs+2 || p==regs+4 || p==regs+8);
 if(!ignore)*p=v;
 writes++;
 assert(!(regs[2] && regs[4]));
}
#include "transfer.h"
int main(void){
 REPORT r={.command=0x406,.messageCount=16,.control=0x14b,.addressLo=0x17110040,
           .data=800,.cfg=0x800080,.reglen=0x100,.bhi=0x100,.bhie=0x224};
 assert(ValidRoute(&r) && InPbl(&r));
 for(ULONG n=0;n<12;n++){
  r.stage=n;
  if(n<4 || n>8){assert(CheckRegister(regs,0x90000000,&r)==STATUS_INVALID_PARAMETER);continue;}
  assert(!CheckRegister(regs,0x90000000,&r));
  assert(r.matched && r.restored);
  for(int i=0;i<64;i++)assert(!regs[i]);
 }
 assert(writes==7);
 r.stage=6;
 assert(CheckRegister(regs,1,&r)==STATUS_INVALID_PARAMETER);
 assert(CheckRegister(regs,0xffff0000,&r)==STATUS_INVALID_PARAMETER);
 for(int i=0;i<6;i++){
  int off=(int[]){2,3,4,8,10,11}[i];
  regs[off]=1;
  assert(CheckRegister(regs,0x90000000,&r)==STATUS_DEVICE_NOT_READY);
  regs[off]=0;
 }
 assert(writes==7);
 ignore=1;
 assert(CheckRegister(regs,0x90000000,&r)==STATUS_DEVICE_DATA_ERROR);
 puts("PASS idle guards, write/readback, restore, no doorbell or simultaneous address + size");
}
