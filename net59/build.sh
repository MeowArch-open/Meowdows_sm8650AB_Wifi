#!/bin/bash
set -eu
cd "$(dirname "$0")"
mkdir -p pkg
k=${WDK_ROOT:-/tmp/zwdk/c}
i=$k/Include/10.0.26100.0
l=$k/Lib/10.0.26100.0/km/ARM64
python ../display/runtime/overlay15.py "$k" >overlay.json
clang-cl /clang:-Wno-invalid-token-paste /clang:-ivfsoverlay /clang:overlay.json /clang:-Wno-nonportable-include-path --target=aarch64-pc-windows-msvc /c /O2 /Zl /kernel /W3 /D_ARM64_ /DARM64 /D_KERNEL_MODE /DNTDDI_VERSION=0x0A00000C /D_WIN32_WINNT=0x0A00 /DKMDF_VERSION_MAJOR=1 /DKMDF_VERSION_MINOR=15 /I"$i/km" /I"$i/shared" /I"$i/km/crt" /I"$k/Include/wdf/kmdf/1.15" zmsi59.c
lld-link /tsaware:no /driver:wdm /base:0x180000000 /filealign:4096 /release /subsystem:native,10.00 /machine:arm64 /entry:FxDriverEntry /nodefaultlib /out:zmsi59.sys zmsi59.obj /libpath:"$l" /libpath:"$k/Lib/wdf/kmdf/ARM64/1.15" wdfdriverentry.lib wdfldr.lib ntoskrnl.lib libcntpr.lib hal.lib wdmguid.lib bufferoverflowfastfailk.lib
source ../touch/userflags.sh
ccuser sample.c -o sample.obj
printf 'LIBRARY kernel32.dll\nEXPORTS\n' >kernel32.def
echo DeviceIoControl FlushFileBuffers CloseHandle CreateFileW ExitProcess GetLastError GetStdHandle GetSystemTimes ReadFile Sleep WriteFile lstrlenA | tr ' ' '\n' >>kernel32.def
llvm-dlltool -m arm64 -d kernel32.def -l kernel32.lib
lld-link /nodefaultlib /machine:arm64 /subsystem:console /entry:start /out:pkg/sample.exe sample.obj kernel32.lib
ccuser bind.c -o bind.obj
printf 'LIBRARY newdev.dll\nEXPORTS\nUpdateDriverForPlugAndPlayDevicesW\n' >newdev.def
llvm-dlltool -m arm64 -d newdev.def -l newdev.lib
lld-link /nodefaultlib /machine:arm64 /subsystem:console /entry:start /out:pkg/bind.exe bind.obj kernel32.lib newdev.lib
