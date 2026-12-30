// Read only known, active ZN67 contexts. Do not follow table pointers.
STATIC VOID N68Banks(EFI_HANDLE Dev) {
  CONST UINTN Base=0x15000000;
  CONST UINT32 Expected[]={0x80000060,0x80000040,0x807f1400};
  if (NR(Base+0x20)!=0x4c017e6b || NR(Base+0x24)!=0x60000047 || (NR(Base)&8)) return;
  for (UINT32 I=0;I<3;I++) {
    UINT32 K=2+I*2;
    UINT32 Smr=NR(Base+0x800+4*K), S2=NR(Base+0xc00+4*K);
    if (Smr!=Expected[I] || S2!=K) {
      NLOG("[ZN68] unexpected slot=%u smr=%x s2=%x skip\n",K,Smr,S2);
      continue;
    }
    NMark(Dev,I==0?"N68 UFS CB2":I==1?"N68 USB CB4":"N68 PCI CB6");
    UINTN Cb=Base+0x80000+K*4096;
    UINT32 S=NR(Cb);
    NLOG("[ZN68] CB=%u SCTLR=%08x M=%u TCR=%08x TCR2=%08x FSR=%08x\n",
         K,S,S&1,NR(Cb+0x30),NR(Cb+0x10),NR(Cb+0x58));
    NLOG("[ZN68] CB=%u TTBR0=%08x:%08x TTBR1=%08x:%08x\n",
         K,NR(Cb+0x24),NR(Cb+0x20),NR(Cb+0x2c),NR(Cb+0x28));
  }
}
