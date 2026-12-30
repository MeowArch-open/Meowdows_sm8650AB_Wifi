  if (R || (NR(Ep+4)&7)) return FALSE;
  CONST UINTN Base=0x15000000;
  if (NR(Base+0x20)!=0x4c017e6b || NR(Base+0x24)!=0x60000047 || NR(Base)!=0x290406) return FALSE;
  CONST UINT32 Expected[]={0x80000060,0x80000040,0x807f1400};
  UINT32 Hits=0;
  for (UINT32 I=0;I<107;I++) {
    UINT32 Smr=NR(Base+0x800+4*I);
    if ((Smr&BIT31) && !((Smr^0x1401)&0x7fff&~(Smr>>16))) Hits++;
  }
  if (Hits!=1) return FALSE;
  for (UINT32 I=0;I<3;I++) {
    UINT32 K=2+I*2;
    if (NR(Base+0x800+4*K)!=Expected[I] || NR(Base+0xc00+4*K)!=K) return FALSE;
  }
  CONST UINTN Cb=Base+0x86000;
  if (NR(Cb)!=0xe0 || NR(Cb+0x30) || NR(Cb+0x10)!=0x60 || NR(Cb+0x58)!=0x400 ||
      NR(Cb+0x20) || NR(Cb+0x24) || NR(Cb+0x28) || NR(Cb+0x2c)) return FALSE;
  NMark(Dev,"N69 CB6 verified");
  return TRUE;
