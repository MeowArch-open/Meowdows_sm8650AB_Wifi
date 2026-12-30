DefinitionBlock ("", "SSDT", 2, "ZORN  ", "WCN7850 ", 1)
{
 Scope (\_SB) {
  Device (PCI0) {
   Name (_HID, EisaId ("PNP0A08"))
   Name (_CID, EisaId ("PNP0A03"))
   Name (_UID, Zero)
   Name (_SEG, Zero)
   Name (_BBN, One)
   Name (_STA, 0x0F)
   Name (_CCA, One)
   Name (_CRS, ResourceTemplate () {
    WordBusNumber (ResourceProducer, MinFixed, MaxFixed, PosDecode, 0,1,1,0,1)
    DWordMemory (ResourceProducer, PosDecode, MinFixed, MaxFixed, NonCacheable, ReadWrite,
                 0,0x60200000,0x61ffffff,0,0x01e00000)
   })
   // Allow the OS to reassign PCI resources on this bridge.
   Method (_DSM, 4, Serialized) {
    If (Arg0 == ToUUID ("e5c937d0-3553-4d7a-9117-ea4d19c3434d")) {
     If (Arg2 == Zero) { Return (Buffer () {0x21}) }
     If (Arg2 == 5) { Return (One) }
    }
    Return (Buffer () {0})
   }
   // Qualcomm FastConnect 7800 at 0000:01:00.0, qcwlan 1.0.4392.1500.
   // Advertise only the disable-flags function. Bit 0 removes EHT.
   Device (WLAN) {
    Name (_ADR, Zero)
    Method (_DSM, 4, Serialized) {
     If ((Arg0 == ToUUID ("f634f534-6147-11ec-90d6-0242ac120003")) && (Arg1 == Zero)) {
      If (Arg2 == Zero) { Return (Buffer (4) {0x05,0,0,0}) }
      If (Arg2 == 2) { Return (One) }
     }
     Return (Buffer () {0})
    }
   }
   // PCIe0 SPI 149..152, device zero, all functions.
   Name (_PRT, Package () {
    Package () {0xFFFF, Zero, Zero, 181},
    Package () {0xFFFF, One, Zero, 182},
    Package () {0xFFFF, 2, Zero, 183},
    Package () {0xFFFF, 3, Zero, 184}
   })
  }
 }
}
