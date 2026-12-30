#define NUM_IRQS 16
typedef struct {
    ULONG version,barBytes,messageCount,configStatus;
    ULONG control,addressLo,addressHi,data;
    ULONG stage,bar,command,probeStatus,reglen,ver,cfg,ctrl,status,bhi,bhie,ee,bhiStatus;
    ULONG dmaStatus,bufferStatus,dmaBits;
    ULONG check,offset,matched,restored,bhiMajor,bhiMinor;
    struct {ULONG vector,irql,message,msi,count;} line[NUM_IRQS];
} REPORT;
