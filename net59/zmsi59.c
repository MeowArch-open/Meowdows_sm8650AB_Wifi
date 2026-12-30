#include <ntddk.h>
#define WDF_TYPE_DEFAULT_SECTION_NAME ".rdata"
#include <wdf.h>
#include <wdmguid.h>
#include "report.h"

#include "transfer.h"
typedef struct {WDFINTERRUPT irq[NUM_IRQS]; ULONG bytes, messages,stage; PHYSICAL_ADDRESS bar; WDFDMAENABLER dma; WDFCOMMONBUFFER buf; ULONG addr; BOOLEAN armed;} DEV;
typedef struct {volatile LONG hits;} IRQ;
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(DEV,Dev)
WDF_DECLARE_CONTEXT_TYPE_WITH_NAME(IRQ,Irq)
DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD Add;
EVT_WDF_DEVICE_PREPARE_HARDWARE Prepare;
EVT_WDF_INTERRUPT_ISR Count;
EVT_WDF_IO_QUEUE_IO_READ Report;
BOOLEAN Count(WDFINTERRUPT irq,ULONG message) {
    UNREFERENCED_PARAMETER(message);
    InterlockedIncrement(&Irq(irq)->hits);
    return TRUE;
}
NTSTATUS Prepare(WDFDEVICE dev,WDFCMRESLIST raw,WDFCMRESLIST tr) {
    if(WdfCmResourceListGetCount(raw)!=WdfCmResourceListGetCount(tr))return STATUS_DEVICE_CONFIGURATION_ERROR;
    DEV *d=Dev(dev);
    if(d->buf)return STATUS_DEVICE_NOT_READY;
    d->stage=d->bytes=d->messages=0; d->bar.QuadPart=0;
    for(ULONG i=0;i<WdfCmResourceListGetCount(raw);i++){
        PCM_PARTIAL_RESOURCE_DESCRIPTOR r=WdfCmResourceListGetDescriptor(raw,i);
        if(!r)return STATUS_DEVICE_CONFIGURATION_ERROR;
        if(r->Type==CmResourceTypeMemory){
            PCM_PARTIAL_RESOURCE_DESCRIPTOR t=WdfCmResourceListGetDescriptor(tr,i);
            if(!t || t->Type!=CmResourceTypeMemory || d->bytes ||
               t->u.Memory.Length!=0x200000 || r->u.Memory.Length!=0x200000 ||
               t->u.Memory.Start.QuadPart!=r->u.Memory.Start.QuadPart ||
               t->u.Memory.Start.QuadPart<0x60200000 || t->u.Memory.Start.QuadPart>0x61e00000 ||
               (t->u.Memory.Start.LowPart&0x1fffff))return STATUS_DEVICE_CONFIGURATION_ERROR;
            d->bytes=t->u.Memory.Length;d->bar=t->u.Memory.Start;
        }
        if(r->Type==CmResourceTypeInterrupt){
            if(!(r->Flags&CM_RESOURCE_INTERRUPT_MESSAGE))return STATUS_DEVICE_CONFIGURATION_ERROR;
            d->messages+=r->u.MessageInterrupt.Raw.MessageCount;
        }
    }
    if(!d->messages || d->messages>NUM_IRQS)return STATUS_DEVICE_CONFIGURATION_ERROR;
    return STATUS_SUCCESS;
}
static NTSTATUS ReadMsi(WDFDEVICE dev,REPORT *r) {
    BUS_INTERFACE_STANDARD bus={0};
    NTSTATUS st=WdfFdoQueryForInterface(dev,&GUID_BUS_INTERFACE_STANDARD,
        (PINTERFACE)&bus,sizeof(bus),1,NULL);
    if(!NT_SUCCESS(st))return st;
    ULONG cfg[64]={0};
    ULONG size=bus.GetBusData(bus.Context,PCI_WHICHSPACE_CONFIG,cfg,0,sizeof(cfg));
    bus.InterfaceDereference(bus.Context);
    if(size!=sizeof(cfg) || cfg[0]!=0x110717cb || cfg[11]!=0x110717cb || (cfg[2]&255)!=1)return STATUS_DEVICE_DATA_ERROR;
    r->command=cfg[1]&65535;
    r->bar=cfg[4]&~15u;
    if((cfg[4]&7)!=4 || cfg[5]!=0 || !r->bar || r->bar!=Dev(dev)->bar.LowPart)
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    ULONG offset=cfg[0x34/4]&0xfc;
    for(int i=0;i<48 && offset>=0x40 && offset<=0xf0;i++){
        ULONG *cap=&cfg[offset/4];
        if((cap[0]&255)==5){
            r->control=cap[0]>>16;
            r->addressLo=cap[1];
            r->addressHi=(r->control&128)?cap[2]:0;
            r->data=cap[(r->control&128)?3:2]&65535;
            return STATUS_SUCCESS;
        }
        offset=(cap[0]>>8)&0xfc;
    }
    return STATUS_NOT_FOUND;
}
static NTSTATUS Probe(DEV *d,REPORT *r){
    if(r->configStatus || !(r->command&2) || !d->bytes)return STATUS_DEVICE_NOT_READY;
    // Offsets from drivers/bus/mhi/common.h. Map 64 KiB of the assigned BAR only.
    PULONG base=MmMapIoSpaceEx(d->bar,0x10000,PAGE_READONLY|PAGE_NOCACHE);
    if(!base)return STATUS_INSUFFICIENT_RESOURCES;
    NTSTATUS result=STATUS_DEVICE_DATA_ERROR;
    r->reglen=READ_REGISTER_ULONG(base);
    if(r->reglen!=MAXULONG && r->reglen){
        r->ver=READ_REGISTER_ULONG(base+0x08/4);
        r->cfg=READ_REGISTER_ULONG(base+0x10/4);
        r->ctrl=READ_REGISTER_ULONG(base+0x38/4);
        r->status=READ_REGISTER_ULONG(base+0x48/4);
        r->bhi=READ_REGISTER_ULONG(base+0x28/4);
        r->bhie=READ_REGISTER_ULONG(base+0x2c/4);
        if(r->bhi>=0x100 && r->bhi<=0xffd0 && !(r->bhi&3)){
            r->ee=READ_REGISTER_ULONG(base+(r->bhi+0x28)/4);
            r->bhiStatus=READ_REGISTER_ULONG(base+(r->bhi+0x2c)/4);
            if(r->ee!=MAXULONG && r->status!=MAXULONG)result=STATUS_SUCCESS;
        }
    }
    MmUnmapIoSpace(base,0x10000);
    return result;
}
static VOID BufferTest(WDFDEVICE dev,REPORT *r){
    DEV *d=Dev(dev);
    r->dmaStatus=r->bufferStatus=STATUS_DEVICE_NOT_READY;
    if(!ValidRoute(r)||d->buf)return;
    WDF_DMA_ENABLER_CONFIG cfg;
    WDF_DMA_ENABLER_CONFIG_INIT(&cfg,WdfDmaProfileScatterGather,SBL_BYTES);
    cfg.WdmDmaVersionOverride=3;
    if(!d->dma){
        r->dmaStatus=WdfDmaEnablerCreate(dev,&cfg,WDF_NO_OBJECT_ATTRIBUTES,&d->dma);
        if(!NT_SUCCESS((NTSTATUS)r->dmaStatus))return;
    }else r->dmaStatus=STATUS_SUCCESS;
    // WDF keeps the common buffer alive through device teardown, without starting DMA.
    r->bufferStatus=WdfCommonBufferCreate(d->dma,SBL_BYTES,WDF_NO_OBJECT_ATTRIBUTES,&d->buf);
    if(!NT_SUCCESS((NTSTATUS)r->bufferStatus))return;
    ULONGLONG a=WdfCommonBufferGetAlignedLogicalAddress(d->buf).QuadPart;
    if(!a || a>MAXULONG-(SBL_BYTES-1) || (a&63)){
        r->bufferStatus=STATUS_INVALID_PARAMETER;
        return;
    }
    ULONGLONG end=a+SBL_BYTES-1;
    while(end){r->dmaBits++;end>>=1;}
    RtlZeroMemory(WdfCommonBufferGetAlignedVirtualAddress(d->buf),SBL_BYTES);
    KeMemoryBarrier();
    d->addr=(ULONG)a;
}
static NTSTATUS Inspect(DEV *d,REPORT *r){
    BOOLEAN allowed=(r->stage==3 || d->armed);
    d->armed=FALSE;
    if(!allowed||!d->buf||!d->addr||!ValidRoute(r))return STATUS_DEVICE_NOT_READY;
    r->probeStatus=Probe(d,r);
    if(r->probeStatus || !InPbl(r))return STATUS_DEVICE_NOT_READY;
    PULONG base=MmMapIoSpaceEx(d->bar,0x1000,PAGE_READWRITE|PAGE_NOCACHE);
    if(!base)return STATUS_INSUFFICIENT_RESOURCES;
    PULONG b=base+0x100/4;
    NTSTATUS st=STATUS_SUCCESS;
    if(r->stage==3){
        r->bhiMinor=READ_REGISTER_ULONG(b);
        r->bhiMajor=READ_REGISTER_ULONG(b+1);
        if(r->bhiMinor==MAXULONG||r->bhiMajor==MAXULONG)st=STATUS_DEVICE_DATA_ERROR;
    }else st=CheckRegister(b,d->addr,r);
    MmUnmapIoSpace(base,0x1000);
    d->armed=NT_SUCCESS(st);
    return st;
}
VOID Report(WDFQUEUE q,WDFREQUEST req,size_t length){
    UNREFERENCED_PARAMETER(length);
    REPORT *r;
    NTSTATUS st=WdfRequestRetrieveOutputBuffer(req,sizeof(*r),(PVOID*)&r,NULL);
    if(!NT_SUCCESS(st)){WdfRequestComplete(req,st);return;}
    WDFDEVICE dev=WdfIoQueueGetDevice(q);
    DEV *d=Dev(dev);
    RtlZeroMemory(r,sizeof(*r));
    r->version=59;r->barBytes=d->bytes;r->messageCount=d->messages;
    if(d->stage>=9){WdfRequestComplete(req,STATUS_NO_MORE_ENTRIES);return;}
    r->stage=d->stage++;
    r->configStatus=ReadMsi(dev,r);
    if(r->stage==1)r->probeStatus=Probe(d,r);
    if(r->stage==2)BufferTest(dev,r);
    if(r->stage>=3)r->check=Inspect(d,r);
    for(ULONG i=0;i<d->messages;i++){
        WDF_INTERRUPT_INFO info;
        WDF_INTERRUPT_INFO_INIT(&info);
        WdfInterruptGetInfo(d->irq[i],&info);
        r->line[i].vector=info.Vector;
        r->line[i].message=info.MessageNumber;
        r->line[i].irql=info.Irql;
        r->line[i].msi=info.MessageSignaled;
        r->line[i].count=InterlockedCompareExchange(&Irq(d->irq[i])->hits,0,0);
    }
    WdfRequestCompleteWithInformation(req,STATUS_SUCCESS,sizeof(*r));
}
#define CHECK(call) do { NTSTATUS rc=(call); if(!NT_SUCCESS(rc)) return rc; } while (0)
NTSTATUS Add(WDFDRIVER driver,PWDFDEVICE_INIT init) {
    UNREFERENCED_PARAMETER(driver);
    DECLARE_CONST_UNICODE_STRING(name,L"\\Device\\ZornMsi59");
    DECLARE_CONST_UNICODE_STRING(link,L"\\DosDevices\\Global\\ZornMsi59");
    DECLARE_CONST_UNICODE_STRING(sd,L"D:P(A;;GA;;;SY)(A;;GR;;;BA)");
    CHECK(WdfDeviceInitAssignName(init,&name));
    CHECK(WdfDeviceInitAssignSDDLString(init,&sd));
    WdfDeviceInitSetIoType(init,WdfDeviceIoBuffered);
    WDF_PNPPOWER_EVENT_CALLBACKS cb;
    WDF_PNPPOWER_EVENT_CALLBACKS_INIT(&cb);
    cb.EvtDevicePrepareHardware=Prepare;
    WdfDeviceInitSetPnpPowerEventCallbacks(init,&cb);
    WDFDEVICE dev;
    WDF_OBJECT_ATTRIBUTES a;
    WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&a,DEV);
    CHECK(WdfDeviceCreate(&init,&a,&dev));
    WdfDeviceSetAlignmentRequirement(dev,FILE_64_BYTE_ALIGNMENT);
    for(ULONG i=0;i<NUM_IRQS;i++){
        WDF_INTERRUPT_CONFIG cfg;
        WDF_INTERRUPT_CONFIG_INIT(&cfg,Count,NULL);
        WDF_OBJECT_ATTRIBUTES_INIT_CONTEXT_TYPE(&a,IRQ);
        CHECK(WdfInterruptCreate(dev,&cfg,&a,&Dev(dev)->irq[i]));
    }
    WDF_IO_QUEUE_CONFIG qc;
    WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&qc,WdfIoQueueDispatchSequential);
    qc.EvtIoRead=Report;
    WDF_OBJECT_ATTRIBUTES_INIT(&a);
    a.ExecutionLevel=WdfExecutionLevelPassive;
    CHECK(WdfIoQueueCreate(dev,&qc,&a,NULL));
    return WdfDeviceCreateSymbolicLink(dev,&link);
}
NTSTATUS DriverEntry(PDRIVER_OBJECT obj,PUNICODE_STRING key) {
    WDF_DRIVER_CONFIG cfg;
    WDF_DRIVER_CONFIG_INIT(&cfg,Add);
    return WdfDriverCreate(obj,key,WDF_NO_OBJECT_ATTRIBUTES,&cfg,WDF_NO_HANDLE);
}
