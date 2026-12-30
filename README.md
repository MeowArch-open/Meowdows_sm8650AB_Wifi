# Meowdows_sm8650AB_Wifi

Windows Wi-Fi PCIe integration and mobile hotspot controls for SM8650-AB devices.

**[Redmi K80 · zorn](https://github.com/MeowArch-open/Meowdows_sm8650AB_Wifi/tree/zorn)** · [All branches](https://github.com/MeowArch-open/Meowdows_sm8650AB_Wifi/branches)

Use `git switch zorn` after cloning to get the complete device checkout. The branch includes its shared sources.

## Shared code

The H114 utility controls Windows mobile hotspot settings. It stores the profile with Windows Credential Manager and resolves logs under the current user's LOCALAPPDATA. Run `bash build.sh` for `hotspot/pkg/Hot114.exe`. Changing the adapter generation separately requires the device helper, a matching local volume profile and supporting firmware.

The Windows WLAN miniport and radio firmware come from the vendor. This tree contains the integration code we maintain. The vendor package, board data, calibration, credentials and network captures are excluded.

### Windows cross-build

Use a case-sensitive Linux checkout, Bash, Python 3, Clang with clang-cl, LLD, llvm-dlltool and the Windows SDK/WDK 10.0.26100.0 ARM64. Point `WDK_ROOT` and `ZORN_WDK` at the kit directory containing Include and Lib. The scripts default to `/tmp/zwdk/c`. KMDF targets additionally use the 1.15 headers and ARM64 libraries. The helper applications use MinGW headers from `/usr/x86_64-w64-mingw32/include`. ASL checks require iasl.

This repository distributes source only. The build does not sign, install or flash anything. Hardware testing and signing require a separate deployment environment.
