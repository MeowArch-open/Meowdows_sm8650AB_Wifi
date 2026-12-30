#include <windows.h>
__declspec(dllimport) BOOL WINAPI UpdateDriverForPlugAndPlayDevicesW(HWND,LPCWSTR,LPCWSTR,DWORD,PBOOL);
void start(void) {
    BOOL reboot=FALSE;
    // Only the single K80 endpoint with its exact subsystem and revision.
    const WCHAR *hw=L"PCI\\VEN_17CB&DEV_1107&SUBSYS_110717CB&REV_01";
    if(!UpdateDriverForPlugAndPlayDevicesW(NULL,hw,L"C:\\Program Files\\ZornPci59\\zmsi59.inf",1|4,&reboot))
        ExitProcess(GetLastError());
    ExitProcess(reboot?3010:0);
}
