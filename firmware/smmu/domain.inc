// Diagnostic boot only. Leave PCI decoding and bus mastering off throughout.
// Keep the firmware domain alive through the immediate cold reset.
typedef struct {
  UINT32 (EFIAPI *Create)(VOID **);
  VOID *Reserved;
  UINT32 (EFIAPI *Attach)(VOID *,CHAR8 *,UINT32,UINT32);
  VOID *Other[5];
  UINT32 (EFIAPI *Configure)(VOID *,UINT32);
} N67_OPS;
typedef struct {
  UINT64 Revision;
  VOID (EFIAPI *Get)(N67_OPS **);
} N67_PROTOCOL;

STATIC VOID N67Check(EFI_HANDLE Dev, UINTN Ep) {
  EFI_GUID Guid={0x54b6d3b4,0x5d33,0x4f91,{0x86,0,0x6c,0x41,0xd5,0xde,0xb1,0x9a}};
  N67_PROTOCOL *Proto=NULL;
  N67_OPS *Ops=NULL;
  VOID *Domain=NULL;
  CHAR8 Name[]="PCIE0";
  UINT32 R;
  if (NR(Ep)!=0x110717cb || (NR(Ep+4)&7) || NR(Ep+0x10)!=0x60200004) return;
  NMark(Dev,"N67 before HAL");
  N61Streams();
  EFI_STATUS S=gBS->LocateProtocol(&Guid,NULL,(VOID **)&Proto);
  NLOG("[ZN67] HAL locate=%r revision=%lx\n",S,Proto?Proto->Revision:0ULL);
  if (EFI_ERROR(S)||!Proto||Proto->Revision!=0x10002||!Proto->Get) return;
  Proto->Get(&Ops);
  if (!Ops||!Ops->Create||!Ops->Configure||!Ops->Attach) return;
  NMark(Dev,"N67 create");
  R=Ops->Create(&Domain);
  NLOG("[ZN67] create=%x\n",R);
  if (R||!Domain) return;
  NMark(Dev,"N67 configure");
  R=Ops->Configure(Domain,0);
  NLOG("[ZN67] configure=%x\n",R);
  if (R||(NR(Ep+4)&7)) return;
  NMark(Dev,"N67 attach PCIE0");
  R=Ops->Attach(Domain,Name,0x03000000,0);
  NLOG("[ZN67] attach=%x cmd=%x\n",R,NR(Ep+4));
  N61Streams();
  NMark(Dev,"N67 finished");
}
