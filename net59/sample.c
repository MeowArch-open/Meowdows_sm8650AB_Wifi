#include <windows.h>
#include <winioctl.h>
typedef ULONGLONG U;
static void print(const char *s) {
    DWORD got;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),s,lstrlenA(s),&got,NULL);
}
static void num(U n) {
    char buf[24],*p=buf+23;
    *p=0;
    do { *--p=(char)('0'+(n%10)); n/=10; } while(n);
    print(p);
}
static void fail(const char *msg0) {
    DWORD err=GetLastError();
    print(msg0); num(err); print("\r\n"); ExitProcess(1);
}
#include "report.h"
static void hex32(ULONG v) {
    char b[9];
    for(int i=7;i>=0;i--){b[i]="0123456789ABCDEF"[v&15];v>>=4;}
    b[8]=0; print(b);
}
void start(void) {
    HANDLE f=CreateFileW(L"\\\\.\\ZornMsi59",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if (f==INVALID_HANDLE_VALUE) fail("open error ");
    REPORT r;
    DWORD bytes;
    if(!ReadFile(f,&r,sizeof(r),&bytes,NULL))fail("read error ");
    if(bytes!=sizeof(r)||r.version!=59||r.messageCount>NUM_IRQS)ExitProcess(2);
    print("BAR bytes=");num(r.barBytes);print(" messages=");num(r.messageCount);
    print(" configStatus=");hex32(r.configStatus);
    print(" control=");hex32(r.control);print(" target=");hex32(r.addressHi);hex32(r.addressLo);
    print(" data=");num(r.data);print("\r\n");
    for(ULONG i=0;i<r.messageCount;i++){
        print("IRQ ");num(i);print(" vector=");num(r.line[i].vector);
        print(" message=");num(r.line[i].message);print(" MSI=");num(r.line[i].msi);
        print(" IRQL=");num(r.line[i].irql);print(" count=");num(r.line[i].count);print("\r\n");
    }
    print("BAR0=");hex32(r.bar);print(" command=");hex32(r.command);
    if(r.stage!=0||r.configStatus||!(r.command&2)) {print(" invalid config, stopping\r\n");ExitProcess(3);}
    print("\r\nA: MHI read\r\n");
    if(!FlushFileBuffers(GetStdHandle(STD_OUTPUT_HANDLE)))fail("flush error ");
    if(!ReadFile(f,&r,sizeof(r),&bytes,NULL))fail("MHI error ");
    if(bytes!=sizeof(r)||r.version!=59||r.stage!=1)ExitProcess(4);
    print("probe=");hex32(r.probeStatus);print(" MHIREGLEN=");hex32(r.reglen);
    print(" MHIVER=");hex32(r.ver);print(" MHICFG=");hex32(r.cfg);
    print(" MHICTRL=");hex32(r.ctrl);print(" MHISTATUS=");hex32(r.status);
    print("\r\nBHIOFF=");hex32(r.bhi);print(" BHIEOFF=");hex32(r.bhie);
    print(" BHI_EXECENV=");hex32(r.ee);print(" BHI_STATUS=");hex32(r.bhiStatus);
    print("\r\nB: prepare 512 KiB, 32-bit common buffer\r\n");
    if(!FlushFileBuffers(GetStdHandle(STD_OUTPUT_HANDLE)))fail("flush error ");
    if(!ReadFile(f,&r,sizeof(r),&bytes,NULL))fail("DMA setup error ");
    if(bytes!=sizeof(r)||r.version!=59||r.stage!=2)ExitProcess(5);
    print("DMA enabler=");hex32(r.dmaStatus);print(" buffer=");hex32(r.bufferStatus);
    print(" end_bits=");num(r.dmaBits);print("\r\n");
    if(r.dmaStatus||r.bufferStatus||!r.dmaBits||r.dmaBits>32)ExitProcess(6);
    const char *steps[]={"map / version","STATUS","address high","address low","size","interrupt vector"};
    for(ULONG i=0;i<6;i++){
        print("Check ");num(i);print(" ");print(steps[i]);print("\r\n");
        if(!FlushFileBuffers(GetStdHandle(STD_OUTPUT_HANDLE)))fail("flush error ");
        if(!ReadFile(f,&r,sizeof(r),&bytes,NULL))fail("read error ");
        if(bytes!=sizeof(r)||r.version!=59||r.stage!=3+i)ExitProcess(7);
        print("status=");hex32(r.check);
        if(!i){
            print(" major=");hex32(r.bhiMajor);print(" minor=");hex32(r.bhiMinor);
        }else{
            print(" offset=");hex32(r.offset);print(" matched=");num(r.matched);
            print(" restored=");num(r.restored);
        }
        print("\r\n");
        if(r.check)ExitProcess(8);
    }
    print("Register checks finished. No transfer requested.\r\n");
    FlushFileBuffers(GetStdHandle(STD_OUTPUT_HANDLE));
    CloseHandle(f);
    ExitProcess(0);
}
