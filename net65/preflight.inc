// Snapshot PCIe, USB and UFS streams, before Windows takes
// ownership. Do not touch translation tables, SMMU configuration or fault state.
STATIC VOID N61Streams(VOID) {
  CONST UINTN Base = 0x15000000;
  UINT32 Id0 = NR(Base + 0x20), Id1 = NR(Base + 0x24), Cr = NR(Base);
  NLOG("[ZN61] SMMU pre-OS ID0=%08x ID1=%08x CR0=%08x\n", Id0, Id1, Cr);
  if (Id0 == MAX_UINT32 || Id1 == MAX_UINT32 || Cr == MAX_UINT32 || !(Id0 & 255)) return;
  BOOLEAN Ext = (Id0 & BIT8) && (Cr & BIT3);
  UINT32 Bits = Ext ? 0xffff : 0x7fff;
  CONST UINT32 Ids[] = {0x1401, 0x1400, 0x40, 0x60, 0x61};
  for (UINTN K = 0; K < ARRAY_SIZE(Ids); K++) {
    UINT32 Hits = 0;
    for (UINTN I = 0; I < (Id0 & 255); I++) {
      UINT32 Smr = NR(Base + 0x800 + 4 * I);
      if ((Smr ^ Ids[K]) & Bits & ~(Smr >> 16)) continue;
      UINT32 S2 = NR(Base + 0xc00 + 4 * I);
      if (!(Ext ? (S2 & BIT10) : (Smr & BIT31))) continue;
      Hits++;
      NLOG("[ZN61] SID=%x slot=%u SMR=%08x S2CR=%08x\n", Ids[K], (UINT32)I, Smr, S2);
    }
    NLOG("[ZN61] SID=%x matches=%u\n", Ids[K], Hits);
  }
}

// The PCI command bus-master bit stays clear. Each BHI test returns the
// register to zero before the next, never arming both a length and address.
STATIC BOOLEAN N61Registers(EFI_HANDLE Dev, UINTN Ep, UINTN Bar, UINT32 Addr) {
  CONST UINTN B = Bar + 0x100;
  CONST UINT32 Off[] = {0x2c, 0xc, 8, 0x10, 0x20};
  CONST CHAR8 *Label[] = {"N61 status", "N61 high", "N61 low", "N61 size", "N61 vector"};
  NMark(Dev, "N61 MHI read");
  UINT32 Len = NR(Bar), Ver = NR(Bar + 8), Cfg = NR(Bar + 0x10);
  UINT32 Bhi = NR(Bar + 0x28), Bhie = NR(Bar + 0x2c);
  NLOG("[ZN61] len=%08x ver=%08x cfg=%08x BHI=%08x BHIE=%08x\n", Len, Ver, Cfg, Bhi, Bhie);
  UINT32 Ctrl = NR(Bar + 0x38), Status = NR(Bar + 0x48);
  NLOG("[ZN61] MHI ctrl=%08x status=%08x cmd=%08x\n",Ctrl,Status,NR(Ep+4));
  if (Len != 0x100 || Cfg != 0x00800080 || Bhi != 0x100 || Bhie != 0x224 ||
      Ctrl || Status) return FALSE;
  NMark(Dev, "N61 BHI read");
  UINT32 Minor = NR(B), Major = NR(B + 4);
  NLOG("[ZN61] BHI major=%08x minor=%08x EE=%08x status=%08x\n",
       Major, Minor, NR(B + 0x28), NR(B + 0x2c));
  if (Minor == MAX_UINT32 || Major == MAX_UINT32 || !Addr || (Addr & 4095)) return FALSE;
  for (UINTN I = 0; I < ARRAY_SIZE(Off); I++) {
    NMark(Dev, Label[I]);
    if ((NR(Ep + 4) & 7) != 2 || NR(B + 0x28)) return FALSE;
    for (UINTN J = 0; J < ARRAY_SIZE(Off); J++) {
      UINT32 Old = NR(B + Off[J]);
      if (Old) {
        NLOG("[ZN61] stop: BHI +%x initially nonzero\n", Off[J]);
        return FALSE;
      }
    }
    UINTN Reg = B + Off[I];
    UINT32 V = Off[I] == 8 ? Addr : (Off[I] == 0x10 ? 0x80000 : 0);
    NW(Reg, V);
    UINT32 Readback = NR(Reg);
    if (V) NW(Reg, 0);
    UINT32 End = NR(Reg);
    NLOG("[ZN61] BHI +%x match=%u restored=%u\n", Off[I],
         (UINT32)(Readback == V), (UINT32)(End == 0));
    if (Readback != V || End) return FALSE;
  }
  return TRUE;
}

STATIC VOID N61Preflight(EFI_HANDLE Dev, UINTN Ep) {
  NMark(Dev, "N61 SMMU read");
  NLOG("[ZN61] RID map ctrl=%08x slot=%08x\n",NR(NP+0x2c00),NR(NP+0x2054));
  N61Streams();
  NMark(Dev, "N61 before decode");
  CONST UINT32 WinBar = 0x61e00000;
  UINT32 Cmd = NR(Ep + 4) & 0xffff, Saved = NR(Ep + 0x10);
  if (NR(Ep) != 0x110717cb || NR(Ep + 0x2c) != 0x110717cb ||
      (NR(Ep + 8) & 0xff) != 1 || (Cmd & 7) || Saved != 0x60200004 ||
      NR(Ep + 0x14) || NR(ND + 0x20) != 0x61f06020) {
    NMark(Dev, "N61 skip PCI identity or BAR");
    return;
  }
  EFI_PHYSICAL_ADDRESS Scratch = 0xffffffff;
  if (EFI_ERROR(gBS->AllocatePages(AllocateMaxAddress, EfiBootServicesData, 128, &Scratch))) {
    NMark(Dev, "N61 skip scratch allocation");
    return;
  }
  BOOLEAN Good = FALSE;
  NW(Ep + 0x10, WinBar);
  if (NR(Ep + 0x10) == (WinBar | 4) && NR(Ep + 0x14) == 0) {
    NW(Ep + 4, Cmd | BIT1);
    if ((NR(Ep + 4) & 7) == BIT1)
      Good = N61Registers(Dev, Ep, WinBar, (UINT32)Scratch);
  }
  NW(Ep + 4, Cmd);
  UINT32 LastCmd = NR(Ep + 4) & 0xffff;
  if (!(LastCmd & 7)) NW(Ep + 0x10, Saved & ~15U);
  UINT32 LastBar = NR(Ep + 0x10);
  gBS->FreePages(Scratch, 128);
  NLOG("[ZN61] preflight=%u cmd=%x BAR0=%x restored=%u\n", (UINT32)Good, LastCmd, LastBar,
       (UINT32)(LastCmd == Cmd && LastBar == Saved));
  NMark(Dev, "N61 PCI remains hidden");
}
