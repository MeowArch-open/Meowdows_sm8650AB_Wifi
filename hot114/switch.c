#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winioctl.h>
#include <shellapi.h>
#if __has_include("local-esp.h")
#include "local-esp.h"
#endif
void *memset(void *p,int v,size_t n){volatile BYTE *d=p;while(n--)*d++=(BYTE)v;return p;}
#if defined(MEOW_ESP_ID) && defined(MEOW_ESP_OFFSET) && defined(MEOW_ESP_LENGTH) && defined(MEOW_ESP_SERIAL)
static int equalGuid(const GUID *a,const GUID *b){
    for(unsigned i=0;i<16;i++)if(((const BYTE*)a)[i]!=((const BYTE*)b)[i])return 0;
    return 1;
}
static int marker(WCHAR *path,int wifi6){
    // Never replace foreign data. Only an exact marker enables the AX branch.
    const char value[]="ZH114-AX";
    CHAR data[10]={0};
    DWORD bytes=0;
    HANDLE f=CreateFileW(path,GENERIC_READ|DELETE,0,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    if(f==INVALID_HANDLE_VALUE){
        if(GetLastError()!=ERROR_FILE_NOT_FOUND)return 41;
        if(!wifi6)return 0;
        f=CreateFileW(path,GENERIC_WRITE|DELETE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f==INVALID_HANDLE_VALUE)return 42;
        BOOL good=WriteFile(f,value,8,&bytes,NULL)&&bytes==8&&FlushFileBuffers(f);
        if(!good){
            FILE_DISPOSITION_INFO del={TRUE};
            SetFileInformationByHandle(f,FileDispositionInfo,&del,sizeof del);
        }
        CloseHandle(f);
        if(!good)return 43;
        f=CreateFileW(path,GENERIC_READ|DELETE,0,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
        if(f==INVALID_HANDLE_VALUE)return 44;
    }
    int result=45;
    if(ReadFile(f,data,sizeof data,&bytes,NULL)&&bytes==8&&!lstrcmpA(data,value)){
        result=0;
        if(!wifi6){
            FILE_DISPOSITION_INFO del={TRUE};
            if(!SetFileInformationByHandle(f,FileDispositionInfo,&del,sizeof del))result=46;
        }
    }
    CloseHandle(f);
    if(!result&&!wifi6&&(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES||GetLastError()!=ERROR_FILE_NOT_FOUND))return 47;
    return result;
}
static int generation(int wifi6){
    const GUID esp={0xc12a7328,0xf81f,0x11d2,{0xba,0x4b,0,0xa0,0xc9,0x3e,0xc9,0x3b}};
    const GUID id=MEOW_ESP_ID;
    SetErrorMode(SEM_FAILCRITICALERRORS);
    WCHAR path[128];
    for(unsigned i=1;i<129;i++){
        wsprintfW(path,L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume%u",i);
        HANDLE h=CreateFileW(path,0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
        if(h==INVALID_HANDLE_VALUE)continue;
        PARTITION_INFORMATION_EX info;
        DWORD n;
        BOOL got=DeviceIoControl(h,IOCTL_DISK_GET_PARTITION_INFO_EX,NULL,0,&info,sizeof info,&n,NULL);
        CloseHandle(h);
        if(!got||n<sizeof info||info.PartitionStyle!=PARTITION_STYLE_GPT||
           info.StartingOffset.QuadPart!=MEOW_ESP_OFFSET||info.PartitionLength.QuadPart!=MEOW_ESP_LENGTH||
           !equalGuid(&info.Gpt.PartitionId,&id)||!equalGuid(&info.Gpt.PartitionType,&esp))continue;
        wsprintfW(path,L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume%u\\",i);
        DWORD serial=0;
        WCHAR fs[24];
        if(!GetVolumeInformationW(path,NULL,0,&serial,NULL,NULL,fs,24)||serial!=MEOW_ESP_SERIAL||lstrcmpiW(fs,L"FAT32"))return 49;
        wsprintfW(path,L"\\\\?\\GLOBALROOT\\Device\\HarddiskVolume%u\\ZH114.CFG",i);
        return marker(path,wifi6);
    }
    return 48;
}
#else
static int generation(int wifi6){
    (void)wifi6;
    return 48;  // no local volume profile, no disk access
}
#endif
void start(void){
    int n=0,rc=99;
    WCHAR **args=CommandLineToArgvW(GetCommandLineW(),&n);
    if(args&&n==2){
        if(!lstrcmpW(args[1],L"wifi6"))rc=generation(1);
        if(!lstrcmpW(args[1],L"wifi7"))rc=generation(0);
    }
    ExitProcess(rc);
}
