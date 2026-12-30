// PBL register preflight only. Never access the BHI transfer doorbell.
#define SBL_BYTES 0x80000u

static BOOLEAN ValidRoute(const REPORT *r){
    return !r->configStatus && (r->command & 6)==6 && r->messageCount==16 &&
        (r->control & 0x71)==0x41 && r->addressHi==0 &&
        r->addressLo==0x17110040 && r->data==800;
}
static BOOLEAN InPbl(const REPORT *r){
    return r->bhi==0x100 && r->bhie==0x224 && r->reglen==0x100 &&
        r->cfg==0x00800080 && !r->ctrl && !r->status && !r->ee && !r->bhiStatus;
}

// Each check begins and ends with idle registers. Never arm a nonzero
// address and size together. Offset and data cannot be selected by callers.
static NTSTATUS CheckRegister(PULONG b, ULONG addr, REPORT *r){
    static const ULONG offset[]={0x2c,0x0c,0x08,0x10,0x20};
    if(r->stage<4 || r->stage>8 || !addr || (addr&63) ||
       addr>MAXULONG-(SBL_BYTES-1))return STATUS_INVALID_PARAMETER;
    if(READ_REGISTER_ULONG(b+0x28/4))return STATUS_DEVICE_NOT_READY;
    for(ULONG i=0;i<5;i++)
        if(READ_REGISTER_ULONG(b+offset[i]/4)!=0)return STATUS_DEVICE_NOT_READY;
    r->offset=offset[r->stage-4];
    PULONG reg=b+r->offset/4;
    ULONG data=r->offset==8?addr:(r->offset==16?SBL_BYTES:0);
    WRITE_REGISTER_ULONG(reg,data);
    r->matched=READ_REGISTER_ULONG(reg)==data;
    if(data)WRITE_REGISTER_ULONG(reg,0);
    r->restored=READ_REGISTER_ULONG(reg)==0;
    return (r->matched && r->restored)?STATUS_SUCCESS:STATUS_DEVICE_DATA_ERROR;
}
