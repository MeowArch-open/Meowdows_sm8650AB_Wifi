#include <windows.h>
#include <winioctl.h>
static void mark(const char *s) {
    DWORD n;
    HANDLE h=GetStdHandle(STD_OUTPUT_HANDLE);
    if (!WriteFile(h,s,lstrlenA(s),&n,NULL) || !FlushFileBuffers(h)) ExitProcess(9);
}
void start(void) {
    HANDLE h=CreateFileW(L"\\\\.\\ZornPci52",GENERIC_WRITE,0,NULL,OPEN_EXISTING,0,NULL);
    if(h==INVALID_HANDLE_VALUE) ExitProcess(GetLastError());
    DWORD n;
    mark("A: before ACPI ZONP\r\n");
    BOOL ok=DeviceIoControl(h,CTL_CODE(FILE_DEVICE_UNKNOWN,0x852,METHOD_BUFFERED,FILE_WRITE_ACCESS),
                        NULL,0,NULL,0,&n,NULL);
    DWORD rc=ok?0:GetLastError();
    mark(ok?"B: ZONP returned 15\r\n":"B: ZONP request failed\r\n");
    CloseHandle(h);
    ExitProcess(rc);
}
