#include <PiDxe.h>
#include <Guid/DxeServices.h>
#include <Protocol/AcpiTable.h>
#define NR(a) (*(volatile UINT32 *)(UINTN)(a))
#define NW(a,v) do { NR(a)=(v); __asm__ volatile("dsb sy":::"memory"); } while(0)
#define NG 0x100000U
#define NP 0x1c00000U
#define ND 0x60000000U
#define NTG(i) (0xf100000U+4096U*(i))
#define NC 0x1d01000U
#define NSM 0x1d07000U
#define NDLY(t) gBS->Stall(t)
#define NLOG(...) DEBUG ((DEBUG_ERROR, __VA_ARGS__))
STATIC BOOLEAN NMap(UINTN B,UINTN L){
 EFI_GUID Id=DXE_SERVICES_TABLE_GUID;
 for(UINTN J=0;J<gST->NumberOfTableEntries;J++){
  EFI_CONFIGURATION_TABLE *C=&gST->ConfigurationTable[J];
  if(!CompareGuid(&Id,&C->VendorGuid))continue;
  EFI_DXE_SERVICES *D=C->VendorTable;
  EFI_GCD_MEMORY_SPACE_DESCRIPTOR M;
  EFI_STATUS S=D->GetMemorySpaceDescriptor(B,&M);
  if(EFI_ERROR(S)||M.BaseAddress+M.Length<B+L)return FALSE;
  if(M.GcdMemoryType==EfiGcdMemoryTypeMemoryMappedIo && (M.Attributes&EFI_MEMORY_UC))return TRUE;
  if(M.GcdMemoryType==EfiGcdMemoryTypeNonExistent){
   S=D->AddMemorySpace(EfiGcdMemoryTypeMemoryMappedIo,B,L,EFI_MEMORY_UC|EFI_MEMORY_XP);
   if(EFI_ERROR(S))return FALSE;
  }else if(M.GcdMemoryType!=EfiGcdMemoryTypeMemoryMappedIo)return FALSE;
  S=D->SetMemorySpaceAttributes(B,L,EFI_MEMORY_UC|EFI_MEMORY_XP);
  NLOG("[ZN47] mapping %x %r\n",(UINT32)B,S);
  return !EFI_ERROR(S);
 }
 return FALSE;
}
STATIC BOOLEAN NPoll(UINTN A,UINT32 Mask,UINT32 Want,UINT32 Count){
 while(Count--){UINT32 V=NR(A);if(V!=MAX_UINT32&&(V&Mask)==Want)return TRUE;NDLY(10);}
 NLOG("[ZN47] timeout %x=%08x\n",(UINT32)A,NR(A));return FALSE;
}
STATIC BOOLEAN NSleepClock(VOID){
 typedef UINT32 (EFIAPI *Rd)(VOID*,UINT32,UINT32,UINT32,UINT32,UINT8*,UINT32,UINT32*);
 typedef UINT32 (EFIAPI *Wr)(VOID*,UINT32,UINT32,UINT32,UINT32,UINT8*,UINT32);
 EFI_GUID Id={0xfa5f306b,0xf47d,0x4ac4,{0xa4,0x7d,0x88,0x2f,0x82,0x04,0xec,0x30}};
 UINT64 *T=NULL;
 if(EFI_ERROR(gBS->LocateProtocol(&Id,NULL,(VOID**)&T))||!T||T[0]!=0x10003||!T[1]||!T[2])return FALSE;
 CONST UINT8 Reg[]={5,0x41,0x46,0x42,0x44,0x40};
 CONST UINT8 Expected[]={0x12,0,128,5,2,1};
 for(UINTN I=0;I<ARRAY_SIZE(Reg);I++){
  UINT8 V=0;UINT32 N=0,A=0xba00+Reg[I];
  Rd Read=(Rd)(UINTN)T[1];
  if(Read(T,0,0,0,A,&V,1,&N)||N!=1)return FALSE;
  if(V==Expected[I])continue;
  if(I<3)return FALSE;
  V=Expected[I];
  if(((Wr)(UINTN)T[2])(T,0,0,0,A,&V,1))return FALSE;
  if(Read(T,0,0,0,A,&V,1,&N)||N!=1||V!=Expected[I])return FALSE;
 }
 return TRUE;
}
STATIC BOOLEAN NPower(UINT64 *R,UINT64 *D){
 typedef EFI_STATUS (EFIAPI *Find)(VOID*,CONST CHAR8*,UINT32*);
 STATIC CONST struct {CONST CHAR8 *Name;UINT32 Addr,Mv,Mode;} Votes[]={
  {"ldoi3",0x44500,1200,7},{"ldoi1",0x44400,880,7},{"smpc3",0x40400,916,0},
  {"smpc2",0x40300,976,0},{"smpi4",0x44000,940,0},{"ldoc3",0x41f00,1200,3},
  {"ldob15",0x40a00,1800,7},{"ldok6",0x40c00,1800,7},{"smpc1",0x40200,1316,7},{"smpc6",0x40600,1864,0}};
 for(UINTN I=0;I<ARRAY_SIZE(Votes);I++){
  UINT32 A=0;
  if(EFI_ERROR(((Find)(UINTN)D[2])(D,Votes[I].Name,&A))||A!=Votes[I].Addr)return FALSE;
 }
 VOID *H=NULL;
 if(!R[6]||!R[11]||!R[19]||EFI_ERROR(((ZT_CREATE)(UINTN)R[6])(2,"zorn-wcn",&H))||!H)return FALSE;
 for(UINTN I=0;I<ARRAY_SIZE(Votes);I++){
  UINT32 Offset[]={0,8,4},Value[]={Votes[I].Mv,Votes[I].Mode,1};
  for(UINTN J=0;J<3;J++){
   if(!Value[J])continue;
   UINT32 Req=0;
   EFI_STATUS S=((ZT_ISSUE)(UINTN)R[19])(H,0,TRUE,Votes[I].Addr+Offset[J],Value[J],&Req);
   if(!EFI_ERROR(S)&&Req)S=((ZT_CHURN)(UINTN)R[11])(H,Req);
   if(EFI_ERROR(S)){NLOG("[ZN47] vote %a %r\n",Votes[I].Name,S);return FALSE;}
  }
 }
 return TRUE;
}
STATIC BOOLEAN NAtu(UINT32 I,UINT32 Type,UINT32 Base,UINT32 Limit,UINT32 Target,UINT32 Flags){
 UINTN A=ND+0x1000+I*0x200;
 NW(A+4,0);NW(A,Type);NW(A+8,Base);NW(A+12,0);NW(A+16,Limit);NW(A+20,Target);NW(A+24,0);
 NW(A+4,0x80000000U|Flags);return NPoll(A+4,0x80000000U|Flags,0x80000000U|Flags,1000);
}
STATIC VOID NMark(EFI_HANDLE Dev,CONST CHAR8 *Step){
 DrawLine(12,Step,COLOR_HEADER);NLOG("[ZN47] %a\n",Step);
 SaveHostLog(Dev,L"\\ZP47.TXT");
}
STATIC BOOLEAN NLink(UINT64 *R,UINT64 *D,EFI_HANDLE Dev){
 NMark(Dev,"N47h map");
 if(!NMap(NG,0x80000)||!NMap(NC,0x6000)||!NMap(NSM,0x7000))return FALSE;
 if((NR(NTG(16))&0x23c)||(NR(NTG(94))&0x23c))return FALSE;
 NMark(Dev,"N47 sleep clock");
 if(!NSleepClock())return FALSE;
 NW(NTG(94)+4,0);NW(NTG(94),0x201);NW(NTG(95),7);NW(NTG(96),3);
 NW(NTG(18)+8,0x7c2);NW(NTG(19)+8,0x7c2);NW(NTG(96)+8,0x7c2);
 NMark(Dev,"N47 CRM");
 for(UINTN I=0;I<ARRAY_SIZE(ZProbe);I++)NW(NC+ZProbe[I][0],ZProbe[I][1]);
 NW(NSM+0x1040,0);NW(NSM+0x1048,0);
 for(UINTN I=0;I<ARRAY_SIZE(ZState);I++)NW(NSM+4*I,ZState[I]);
 for(UINTN I=0;I<ARRAY_SIZE(ZBranch);I++)NW(NSM+0x1000+4*I,ZBranch[I]);
 NW(NSM+0x1090,1);NDLY(1000);
 NMark(Dev,"N47 power");
 if(!NPower(R,D))return FALSE;
 NDLY(300000);
 NW(NTG(16)+4,2);NW(NTG(16),0x3c3);NDLY(2000);
 for(UINTN I=0;I<ARRAY_SIZE(ZPwr);I++){
  UINT32 Off=ZPwr[I][0],Old=Off==0x1020?NR(NC+0x1000):0;
  NW(NC+Off,ZPwr[I][1]);
  if(Off==0x1020){
   for(UINTN J=0;J<100&&NR(NC+0x1000)==Old;J++)NDLY(100);
   NLOG("[ZN47] crm %x to %x\n",Old,NR(NC+0x1000));
  }
 }
 NMark(Dev,"N47 GCC");
 NW(0x1ff1100,NR(0x1ff1100)|1);
 NW(NG+0x5214c,NR(NG+0x5214c)&~8U);NW(NG+0x6c000,NR(NG+0x6c000)&~1U);
 if(!NPoll(NG+0x6c000,BIT31,BIT31,2000))return FALSE;
 NW(NG+0x6b078,0);NW(NG+0x6b074,3);
 if(!NPoll(NG+0x6b074,1,0,2000))return FALSE;
 NW(NG+0x6b058,2);NW(NG+0x6b05c,0x100001);NW(NG+0x6b058,0x13);
 if(!NPoll(NG+0x6b058,1,0,2000))return FALSE;
 NW(NG+0x6b058,0);NW(NG+0x52008,NR(NG+0x52008)|0x6f);
 NW(NG+0x52000,NR(NG+0x52000)|BIT12|BIT19|BIT22);NDLY(1000);
 CONST UINT32 Gate[]={0x6b020,0x6b02c,0x6b038,0x6b03c,0x6b01c,0x10058,0x10064,0x10074,0x6b054};
 // gcc-sm8650.c and clk-branch.c: HWCG can report halted while idle.
 UINT32 V8=NR(NG+0x52008),V0=NR(NG+0x52000);
 NLOG("[ZN47] votes %08x %08x\n",V8,V0);
 if((V8&0x6f)!=0x6f||(V0&0x481000)!=0x481000)return FALSE;
 BOOLEAN GatesOk=TRUE;
 for(UINTN I=0;I<ARRAY_SIZE(Gate);I++){
  UINT32 Off=Gate[I],Val=NR(NG+Off);
  BOOLEAN Skip=Off==0x10064||Off==0x10074||Off==0x6b02c||
   ((Off==0x10058||Off==0x6b038||Off==0x6b020)&&(Val&BIT1));
  NLOG("[ZN47] gate %x=%08x skip=%u\n",Off,Val,(UINT32)Skip);
  if(Val==MAX_UINT32||(!Skip&&!NPoll(NG+Off,BIT31,0,2000)))GatesOk=FALSE;
 }
 if(!GatesOk)return FALSE;
 NMark(Dev,"N47 PHY");
 NW(NG+0x6b000,1);NW(NG+0x6c014,1);NDLY(1000);
 NW(NG+0x6b000,0);NW(NG+0x6c014,0);NDLY(1000);
 CONST UINT32 Parf[][2]={{0x1000,4},{0x20,0},{0x40,0x900},{0x350,0},{0,0x365e},{0x174,0x13},{0x22c,0},{0x22c,0x7f80d202},{0x358,0x4000000},{0x1a8,0x80000014}};
 for(UINTN I=0;I<ARRAY_SIZE(Parf);I++)NW(NP+Parf[I][0],Parf[I][1]);
 NW(NG+0x6c01c,1);NDLY(1000);NW(NG+0x6c01c,0);NDLY(1000);
 NW(NG+0x6b070,0);NW(NG+0x52008,NR(NG+0x52008)|BIT4);
 for(UINTN I=0;I<ARRAY_SIZE(ZornPhy);I++){
  NW(NP+0x6000+ZornPhy[I][0],ZornPhy[I][1]);if(ZornPhy[I][2])NDLY(ZornPhy[I][2]);
 }
 if(!NPoll(NP+0x6214,BIT6,0,20000)||!NPoll(NG+0x6b048,BIT31,0,2000))return FALSE;
 NDLY(12000);NW(NP+0x2c4,0x68);NW(NP+0x2c4,0x168);
 NMark(Dev,"N47 DBI");
 UINT32 Root=NR(ND);
 NLOG("[ZN47] root=%08x\n",Root);
 if(!Root||Root==MAX_UINT32)return FALSE;
 NW(ND+0x714,0x8000020);NW(NTG(94)+4,2);NDLY(1000);
 UINT32 Saved=NR(ND+0x8bc);
 NW(ND+0x8bc,Saved|1);NW(ND+0x80c,0x130190);
 NW(ND+0x890,0x2001);NW(ND+0x8a8,0xc000060);NW(ND+0x890,0x2000);NW(ND+0x8ac,0x155a0);
 NW(ND+0x154,0x55555555);NW(ND+0x8bc,Saved&~1U);
 NW(ND+0xa0,0x10041);NW(ND+0x78,0x105810);NW(NP+0x1b0,0x100);
 if(!NPoll(ND+0x72c,BIT4|BIT29,BIT4,100000))return FALSE;
 NDLY(100000);
 NMark(Dev,"N47 CFG");
 NW(ND+0x18,0x10100);NW(ND+0x20,0x61f06020);NW(ND+0x24,0xfff0);
 NW(ND+4,(NR(ND+4)&0xffff)|6);
 // Type 0 on this link aliases every slot to the only endpoint.
 // Limit it to slot zero. Use an unroutable Type 1 request for slots 1..31.
 if(!NAtu(0,4,0x60100000,0x60107fff,0x01000000,BIT28))return FALSE;
 if(!NAtu(1,5,0x60108000,0x601fffff,0x7f000000,0))return FALSE;
 NLOG("[ZN47] ATU limits %08x %08x\n",NR(ND+0x1010),NR(ND+0x1210));
 UINT32 Id=NR(0x60100000);
 NLOG("[ZN47] endpoint=%08x link=%08x\n",Id,NR(ND+0x80));
 if(Id!=0x110717cb)return FALSE;
 UINT32 Aliases=0;
 for(UINT32 Slot=1;Slot<32;Slot++){
  UINT32 Other=NR(0x60100000U+(Slot<<15));
  if((Other&0xffff)!=0xffff&&(Other&0xffff)!=0)Aliases|=1U<<Slot;
 }
 NLOG("[ZN47] extra slots=%08x d0f1=%08x d1f0=%08x\n",Aliases,NR(0x60101000),NR(0x60108000));
 if(Aliases||NR(0x60100000)!=Id)return FALSE;
 if(!NAtu(2,0,0x60200000,0x61ffffff,0x60200000,0))return FALSE;
 // K80 Android assigns this 64-bit 2 MiB BAR at the start of the window.
 // Leave memory decode and bus mastering off until the OS enables them.
 UINT32 Ep=0x60100000,Bar=NR(Ep+0x10);
 NLOG("[ZN47] BAR0=%08x cmd=%08x pin=%08x\n",Bar,NR(Ep+4),NR(Ep+0x3c));
 if((Bar&7)!=4)return FALSE;
 NW(Ep+4,NR(Ep+4)&0xfff9);
 NW(Ep+0x14,0);NW(Ep+0x10,0x60200000);
 NLOG("[ZN47] BAR0 now=%08x upper=%08x bridge=%08x\n",NR(Ep+0x10),NR(Ep+0x14),NR(ND+0x20));
 if((NR(Ep+0x10)&0xfffffff0)!=0x60200000||NR(Ep+0x14)!=0)return FALSE;
 // PCIe0 RID 0x100 -> SID 0x1401, offset 1 from the 0x1400 base.
 NLOG("[ZN47] SID ctrl=%08x default=%08x entry=%08x\n",NR(NP+0x2c00),NR(NP+0x2000),NR(NP+0x2054));
 // qcom_pcie_config_sid_1_9_0: reset the 256-entry table before
 // installing the single downstream RID. CRC8(01 00, polynomial 7) = 0x15.
 if((NR(Ep+4)&BIT2)||NR(NP+0x2c00)==MAX_UINT32)return FALSE;
 for(UINTN I=0;I<256;I++)NW(NP+0x2000+4*I,0);
 NW(NP+0x2054,0x01000100);
 NW(NP+0x2c00,NR(NP+0x2c00)&~1U);
 NLOG("[ZN47] SID after ctrl=%08x default=%08x entry=%08x\n",NR(NP+0x2c00),NR(NP+0x2000),NR(NP+0x2054));
 if((NR(NP+0x2c00)&1)||NR(NP+0x2000)||NR(NP+0x2054)!=0x01000100)return FALSE;
 EFI_GUID Guid=EFI_ACPI_TABLE_PROTOCOL_GUID;
 EFI_ACPI_TABLE_PROTOCOL *Acpi=NULL;
 UINTN Key=0,Key2=0;
 NMark(Dev,"N47 WCN7850");
 if(EFI_ERROR(gBS->LocateProtocol(&Guid,NULL,(VOID**)&Acpi))||!Acpi)return FALSE;
 EFI_STATUS S=Acpi->InstallAcpiTable(Acpi,ZMcfg,sizeof(ZMcfg),&Key);
 if(EFI_ERROR(S))return FALSE;
 S=Acpi->InstallAcpiTable(Acpi,ZPci,sizeof(ZPci),&Key2);
 if(EFI_ERROR(S))Acpi->UninstallAcpiTable(Acpi,Key);
 NLOG("[ZN47] PCI0=%r\n",S);
 return !EFI_ERROR(S);
}
