#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
k=${WDK_ROOT:-/tmp/zwdk/c}
i=$k/Include/10.0.26100.0
sed "s/'km',/'winrt','km',/" ../display/runtime/overlay15.py >overlay.py;python overlay.py "$k" >overlay.json
python ids.py "$i" >ids.h
files=(hot.c)
if [[ -f switch.c ]]; then files+=(switch.c); fi
for src in "${files[@]}"; do
clang-cl /clang:-Wno-microsoft-enum-forward-reference /clang:-Wno-pragma-pack /clang:-Wno-ignored-pragma-intrinsic /clang:-Wno-ignored-attributes /clang:-Wno-microsoft-anon-tag /clang:-ivfsoverlay /clang:overlay.json /clang:-Wno-nonportable-include-path /clang:-Wno-unknown-pragmas /clang:-Wno-invalid-token-paste --target=aarch64-pc-windows-msvc /c /O2 /Zl /W3 /WX /GS- /D_ARM64_ /DARM64 /DNTDDI_VERSION=0x0A000010 /D_WIN32_WINNT=0x0A00 /I"$i/um" /I"$i/shared" /I"$i/km/crt" /I"$i/ucrt" /I"$i/winrt" /I"$i/km/crt" "$src"
done
mkdir -p pkg
make_imports() {
  local dll="$1"
  shift
  { printf 'LIBRARY %s.dll\nEXPORTS\n' "$dll"; printf '%s\n' "$@"; } >"$dll.def"
  llvm-dlltool -m arm64 -d "$dll.def" -l "$dll.lib"
}
make_imports combase WindowsCreateString WindowsDeleteString RoInitialize RoUninitialize RoGetActivationFactory RoActivateInstance
make_imports bcrypt BCryptGenRandom
make_imports advapi32 CredReadW CredWriteW CredFree RegOpenKeyExA RegCloseKey RegQueryValueExA RegSetValueExA RegDeleteValueA RegFlushKey
make_imports shell32 ShellExecuteExW CommandLineToArgvW
make_imports wlanapi WlanGetInterfaceCapability WlanOpenHandle WlanEnumInterfaces WlanCloseHandle WlanFreeMemory
make_imports user32 wsprintfA wsprintfW PeekMessageW TranslateMessage DispatchMessageW SetWindowTextW MessageBoxW EnableWindow SendMessageW GetWindowTextW InvalidateRect CreateWindowExW DefWindowProcW LoadCursorW RegisterClassW AdjustWindowRect SystemParametersInfoW ShowWindow SetTimer GetMessageW IsDialogMessageW DestroyWindow
make_imports gdi32 CreateFontW
make_imports kernel32 GetEnvironmentVariableW WriteFile ReadFile CloseHandle CreateFileW ExitProcess FlushFileBuffers GetTickCount Sleep WaitForSingleObject lstrlenW lstrcmpiA lstrcmpA lstrcmpW lstrcmpiW CreateMutexW GetLastError GetModuleHandleW GetExitCodeProcess WideCharToMultiByte GetCommandLineW GetVolumeInformationW GetFileAttributesW SetFileInformationByHandle DeviceIoControl SetErrorMode
lld-link /nodefaultlib /machine:arm64 /timestamp:0 /subsystem:windows /entry:start /out:pkg/Hot114.exe hot.obj combase.lib bcrypt.lib kernel32.lib user32.lib shell32.lib advapi32.lib wlanapi.lib gdi32.lib
if [[ -f switch.c ]]; then
    lld-link /nodefaultlib /machine:arm64 /timestamp:0 /subsystem:windows /entry:start /out:pkg/Switch114.exe switch.obj kernel32.lib user32.lib shell32.lib advapi32.lib
fi
printf '%s\r\n' '@echo off' 'cd /d "C:\Program Files\ZornHot114" || exit /b 1' 'start "" "C:\Program Files\ZornHot114\Hot114.exe"' >pkg/desktop.cmd
files=(pkg/Hot114.exe pkg/desktop.cmd)
if [[ -f switch.c ]]; then files+=(pkg/Switch114.exe); fi
sha256sum "${files[@]}" >package.sha
