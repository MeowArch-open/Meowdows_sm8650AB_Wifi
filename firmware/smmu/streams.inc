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
