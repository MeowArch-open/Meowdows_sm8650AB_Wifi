# Meowdows_sm8650AB_Wifi

Windows Wi-Fi PCIe integration and mobile hotspot controls for SM8650-AB devices.

## Redmi K80 · zorn

The K80 uses WCN7850 with PCIe0. `net80/pci.asl` and `hot113/pci.asl` describe the normal and Wi-Fi 6 profiles. The platform fragments cover PHY setup, stream validation and the coherent CB6 path. Build both tables and the utilities with `bash build.sh`. The optional `--diagnostic` also builds the retired ZGate and ZMSI probes. Do not bind these in place of the vendor driver.

`Switch114.exe` only toggles the ZH114.CFG generation marker when the ESP identity matches. The default build returns 48 without opening a volume for this operation. An ignored `hot114/local-esp.h` must define all four values for the installation, `MEOW_ESP_ID` as a GUID initializer, `MEOW_ESP_OFFSET` and `MEOW_ESP_LENGTH` in bytes, and `MEOW_ESP_SERIAL` for FAT32. The old H112 registry rollback for one specific installation is excluded.

## Shared code

The H114 utility controls Windows mobile hotspot settings. It stores the profile with Windows Credential Manager and resolves logs under the current user's LOCALAPPDATA. Run `bash build.sh` for `hot114/pkg/Hot114.exe`. Changing the adapter generation separately requires the device helper, a matching local volume profile and supporting firmware.

The Windows WLAN miniport and radio firmware come from the vendor. This tree contains the integration code we maintain. The vendor package, board data, calibration, credentials and network captures are excluded.

### Windows cross-build

Use a case-sensitive Linux checkout, Bash, Python 3, Clang with clang-cl, LLD, llvm-dlltool and the Windows SDK/WDK 10.0.26100.0 ARM64. Point `WDK_ROOT` and `ZORN_WDK` at the kit directory containing Include and Lib. The scripts default to `/tmp/zwdk/c`. KMDF targets additionally use the 1.15 headers and ARM64 libraries. The helper applications use MinGW headers from `/usr/x86_64-w64-mingw32/include`. ASL checks require iasl.

This repository distributes source only. The build does not sign, install or flash anything. Hardware testing and signing require a separate deployment environment.
