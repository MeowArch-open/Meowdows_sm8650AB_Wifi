"""Select the coherent mode of the K80 firmware's PCIe0 domain only."""
from hashlib import sha256


def coherent(root, domain, checks):
    hal = root / "Binaries/zorn/QcomPkg/Drivers/HALIOMMUDxe/HALIOMMUDxe.efi"
    # Ops[8] -> 0x2098, mode 0 -> 0xe0, mode 1 -> 0x0a9f00e0.
    if sha256(hal.read_bytes()).hexdigest() != "b1f87ae01b46daea3bd738c1452c606ab755e73b78d6c79d2e41e899d8fdcb45":
        raise ValueError("Unknown HALIOMMU firmware")
    call = "Ops->Configure(Domain,0)"
    cb = "  if (NR(Cb)!=0xe0 ||"
    if domain.count(call) != 1 or checks.count(cb) != 1:
        raise ValueError("Unexpected domain setup")
    domain = domain.replace(call, "Ops->Configure(Domain,1)")
    domain = domain.replace("N67 configure", "N79 PCI coherent")
    # SMR/S2CR ownership has been verified by the common preflight.
    checks = checks.replace(cb, r'''  UINT32 UfsCtl=NR(Base+0x82000), UsbCtl=NR(Base+0x84000), PciCtl=NR(Cb);
  NLOG("[ZN69] N79 SCTLR UFS=%08x USB=%08x PCI=%08x\n",UfsCtl,UsbCtl,PciCtl);
  if (UfsCtl!=0x0a9f00e0 || UsbCtl!=0xe0 || PciCtl!=UfsCtl) return FALSE;
  if ((NR(Ep+4)&7) ||''')
    return domain, checks.replace("N76 CB6 verified", "N79 CB6 coherent verified")
