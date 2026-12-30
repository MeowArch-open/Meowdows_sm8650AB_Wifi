#include <ntddk.h>
#define WDF_TYPE_DEFAULT_SECTION_NAME ".rdata"
#include <wdf.h>
#include <acpiioct.h>
DRIVER_INITIALIZE DriverEntry;
EVT_WDF_DRIVER_DEVICE_ADD Add;
EVT_WDF_IO_QUEUE_IO_DEVICE_CONTROL Control;
// Only request the fixed ZONP method on this ACPI device. No arguments
// from userspace and no MMIO access. No action in DriverEntry or D0Entry.
VOID Control(WDFQUEUE queue,WDFREQUEST req,size_t out,size_t in,ULONG code){
    NTSTATUS st=STATUS_INVALID_DEVICE_REQUEST;
    if (code==CTL_CODE(FILE_DEVICE_UNKNOWN,0x852,METHOD_BUFFERED,FILE_WRITE_ACCESS) && !in && !out) {
        ACPI_EVAL_INPUT_BUFFER arg={0};
        arg.Signature=ACPI_EVAL_INPUT_BUFFER_SIGNATURE;
        RtlCopyMemory(arg.MethodName,"ZONP",4);
        union {ACPI_EVAL_OUTPUT_BUFFER value; UCHAR bytes[128];} ret={0};
        WDF_MEMORY_DESCRIPTOR a,b;
        WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(&a,&arg,sizeof(arg));
        WDF_MEMORY_DESCRIPTOR_INIT_BUFFER(&b,&ret,sizeof(ret));
        WDF_REQUEST_SEND_OPTIONS opts;
        WDF_REQUEST_SEND_OPTIONS_INIT(&opts,WDF_REQUEST_SEND_OPTION_TIMEOUT);
        WDF_REQUEST_SEND_OPTIONS_SET_TIMEOUT(&opts,WDF_REL_TIMEOUT_IN_SEC(10));
        ULONG_PTR n=0;
        st=WdfIoTargetSendIoctlSynchronously(WdfDeviceGetIoTarget(WdfIoQueueGetDevice(queue)),
              NULL,IOCTL_ACPI_EVAL_METHOD,&a,&b,&opts,&n);
        if(NT_SUCCESS(st) && (n<sizeof(ACPI_EVAL_OUTPUT_BUFFER) ||
           ret.value.Signature!=ACPI_EVAL_OUTPUT_BUFFER_SIGNATURE || ret.value.Count!=1 ||
           ret.value.Argument[0].Type!=ACPI_METHOD_ARGUMENT_INTEGER ||
           ret.value.Argument[0].Argument!=15)) st=STATUS_DEVICE_PROTOCOL_ERROR;
    }
    WdfRequestComplete(req,st);
}
#define CHECK(call) do { NTSTATUS rc=(call); if(!NT_SUCCESS(rc)) return rc; } while (0)
NTSTATUS Add(WDFDRIVER driver,PWDFDEVICE_INIT init) {
    UNREFERENCED_PARAMETER(driver);
    DECLARE_CONST_UNICODE_STRING(name,L"\\Device\\ZornPci52");
    DECLARE_CONST_UNICODE_STRING(link,L"\\DosDevices\\Global\\ZornPci52");
    DECLARE_CONST_UNICODE_STRING(sd,L"D:P(A;;GA;;;SY)(A;;GA;;;BA)");
    CHECK(WdfDeviceInitAssignName(init,&name));
    CHECK(WdfDeviceInitAssignSDDLString(init,&sd));
    WDFDEVICE dev;
    CHECK(WdfDeviceCreate(&init,WDF_NO_OBJECT_ATTRIBUTES,&dev));
    WDF_IO_QUEUE_CONFIG qc;
    WDF_IO_QUEUE_CONFIG_INIT_DEFAULT_QUEUE(&qc,WdfIoQueueDispatchSequential);
    qc.PowerManaged=WdfTrue;
    qc.EvtIoDeviceControl=Control;
    WDF_OBJECT_ATTRIBUTES attr;
    WDF_OBJECT_ATTRIBUTES_INIT(&attr);
    attr.ExecutionLevel=WdfExecutionLevelPassive;
    CHECK(WdfIoQueueCreate(dev,&qc,&attr,NULL));
    return WdfDeviceCreateSymbolicLink(dev,&link);
}
NTSTATUS DriverEntry(PDRIVER_OBJECT obj,PUNICODE_STRING key) {
    WDF_DRIVER_CONFIG cfg;
    WDF_DRIVER_CONFIG_INIT(&cfg,Add);
    return WdfDriverCreate(obj,key,WDF_NO_OBJECT_ATTRIBUTES,&cfg,WDF_NO_HANDLE);
}
