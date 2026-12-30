#include "session.h"
enum {SAVE=101,GO,STOP,SHOW};
static HWND root,nameBox,passBox,reveal,genBox,bandBox,authBox,saveBtn,startBtn,stopBtn,status,clients;
static HINSTANCE instance;
static HFONT font,heading;
static int busy,current,wide,scale=100,manual;
static int px(int v){return (v*scale+50)/100;}
static void waitUi(DWORD ms){
    DWORD start=GetTickCount();
    do{
        MSG msg;
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        Sleep(15);
    }while(GetTickCount()-start<ms);
}
static void tell(const WCHAR *text){SetWindowTextW(status,text);}
static void error(const WCHAR *reason,DWORD code){
    WCHAR text[240];
    wsprintfW(text,L"%s  (0x%08X)",reason,code);
    tell(text);
}
static int phy(void){
    HANDLE h=NULL;
    DWORD v=0;
    WLAN_INTERFACE_INFO_LIST *list=NULL;
    int gen=0;
    if(WlanOpenHandle(2,NULL,&v,&h))return 0;
    if(!WlanEnumInterfaces(h,NULL,&list)&&list){
        for(DWORD n=0;n<list->dwNumberOfItems;n++){
            WLAN_INTERFACE_CAPABILITY *cap=NULL;
            if(WlanGetInterfaceCapability(h,&list->InterfaceInfo[n].InterfaceGuid,NULL,&cap)||!cap)continue;
            for(DWORD j=0;j<cap->dwNumberOfSupportedPhys&&j<WLAN_MAX_PHY_INDEX;j++){
                if(cap->dot11PhyTypes[j]==dot11_phy_type_eht)gen=7;
                if(cap->dot11PhyTypes[j]==dot11_phy_type_he&&gen<6)gen=6;
            }
            WlanFreeMemory(cap);
        }
        WlanFreeMemory(list);
    }
    WlanCloseHandle(h,NULL);
    return gen;
}
static DWORD admin(const WCHAR *action){
    SHELLEXECUTEINFOW x={0};
    x.cbSize=sizeof x;x.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
    x.hwnd=root;x.lpVerb=L"runas";
    x.lpFile=L"C:\\Program Files\\ZornHot114\\Switch114.exe";
    x.lpDirectory=L"C:\\Program Files\\ZornHot114";
    x.lpParameters=action;x.nShow=SW_HIDE;
    if(!ShellExecuteExW(&x))return GetLastError();
    if(!x.hProcess)return ERROR_INVALID_HANDLE;
    while(WaitForSingleObject(x.hProcess,80)==WAIT_TIMEOUT)waitUi(15);
    DWORD rc=99;
    GetExitCodeProcess(x.hProcess,&rc);
    CloseHandle(x.hProcess);
    note("Helper rc=%u\r\n",rc,0,0);
    return rc;
}
static int changeCap(DWORD gen){
    if(gen==saved.gen&&(!manual||current==(int)gen))return 1;
    if(MessageBoxW(root,L"Update the adapter limit for the next hot114 boot?\n\nThis affects the whole Wi-Fi adapter. Only the generation flag is written to the EFI partition. Your network name and password stay in Windows.",L"Wi-Fi generation",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return FALSE;
    DWORD rc=admin(gen==6?L"wifi6":L"wifi7");
    if(!rc)return 2;
    if(rc==ERROR_CANCELLED){tell(L"Cancelled. Your saved settings are unchanged.");return 0;}
    WCHAR why[260];
    wsprintfW(why,L"Firmware preference could not be set (code %u).\nSave this profile anyway? To apply the limit, boot with test.sh %s.",rc,gen==6?L"hot113":L"mobile");
    return MessageBoxW(root,why,L"Manual boot required",MB_YESNO|MB_ICONWARNING)==IDYES?3:0;
}
static int commit(void){
    Settings s={0};int ok=0;
    s.magic=MAGIC;
    s.gen=SendMessageW(genBox,CB_GETCURSEL,0,0)==1?6:7;
    s.band=(DWORD)SendMessageW(bandBox,CB_GETCURSEL,0,0)+1;
    s.auth=(DWORD)SendMessageW(authBox,CB_GETCURSEL,0,0);
    GetWindowTextW(nameBox,s.name,ARRAYSIZE(s.name));
    GetWindowTextW(passBox,s.pass,ARRAYSIZE(s.pass));
    const WCHAR *issue=invalid(&s);
    if(issue){tell(issue);goto out;}
    int result=changeCap(s.gen);
    if(!result)goto out;
    if(!saveProfile(&s)){
        DWORD rc=GetLastError();
        if(result==2 && s.gen!=saved.gen && admin(saved.gen==6?L"wifi6":L"wifi7"))tell(L"Save failed. Check the Wi-Fi limit next boot.");
        else error(L"Windows could not save your profile.",rc);
        goto out;
    }
    BOOL changed=saved.gen!=s.gen;
    saved=s;ok=1;
    manual=result==3;
    if(manual)tell(saved.gen==6?L"Saved. Use test.sh hot113 for Wi-Fi 6.":L"Saved. Use test.sh mobile for Wi-Fi 7.");
    else if(changed||(current&&current!=(int)saved.gen))
        tell(L"Saved. The Wi-Fi limit applies next hot114 boot.");
    else tell(L"Saved for this Windows account.");
out:
    SecureZeroMemory(&s,sizeof s);return ok;
}
static void lockUI(int running){
    HWND a[]={nameBox,passBox,genBox,bandBox,authBox,saveBtn,startBtn};
    for(unsigned i=0;i<ARRAYSIZE(a);i++)EnableWindow(a[i],!running);
    EnableWindow(stopBtn,running);
}
static void handle(int id){
    if(id==SHOW){
        SendMessageW(passBox,EM_SETPASSWORDCHAR,SendMessageW(reveal,BM_GETCHECK,0,0)==BST_CHECKED?0:0x2022,0);
        InvalidateRect(passBox,NULL,TRUE);
        return;
    }
    if(id==STOP){
        tell(stopOwned()?L"Hotspot off. Your mobile connection is unchanged.":L"Check the hotspot switch in Windows Settings.");
    }else if((id==SAVE||id==GO)&&!owned){
        if(!commit()||id==SAVE)return;
        current=phy();
        if(current&&current!=(int)saved.gen){
            if(MessageBoxW(root,L"The new limit takes effect next hot114 boot. Share now with the current Wi-Fi capability?",L"Use current Wi-Fi?",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
        }
        if(closing)return;
        lockUI(1);tell(L"Starting hotspot...");
        HRESULT hr=launch(&saved);
        if(FAILED(hr)){
            if(!ready)tell(L"Connect cellular in Settings and confirm the connection first.");
            else if(hr==E_NOTIMPL)tell(L"This band or WPA mode is unavailable. Try 5 GHz and WPA2.");
            else error(L"Check cellular and turn off the system hotspot.",hr);
        }else if(owned)tell(L"Sharing mobile data. Leave this window open.");
        else tell(L"Windows stopped sharing. Check the hotspot switch.");
    }
    lockUI(owned);
}
static HWND widget(LPCWSTR cls,LPCWSTR text,int x,int y,int width,int height,DWORD flags,int id){
    if(wide&&y>=278){x+=386;y-=254;}
    HWND h=CreateWindowExW(0,cls,text,WS_VISIBLE|WS_CHILD|flags,px(x),px(y),px(width),px(height),root,(HMENU)(UINT_PTR)id,instance,NULL);
    if(!h)ExitProcess(5);
    SendMessageW(h,WM_SETFONT,(WPARAM)font,TRUE);
    return h;
}
static HWND label(LPCWSTR text,int y){
    return widget(L"STATIC",text,22,y,354,23,SS_LEFT|SS_NOPREFIX,0);
}
static HWND combo(int x,int y,int width,PCWSTR a,PCWSTR b,PCWSTR c,int selected){
    HWND h=widget(L"COMBOBOX",L"",x,y,width,148,WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,0);
    SendMessageW(h,CB_ADDSTRING,0,(LPARAM)a);SendMessageW(h,CB_ADDSTRING,0,(LPARAM)b);
    if(c)SendMessageW(h,CB_ADDSTRING,0,(LPARAM)c);
    SendMessageW(h,CB_SETCURSEL,selected,0);
    return h;
}
static void form(void){
    font=CreateFontW(-px(16),0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    heading=CreateFontW(-px(24),0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    HWND title=widget(L"STATIC",L"Mobile hotspot",22,16,354,35,SS_LEFT,0);
    SendMessageW(title,WM_SETFONT,(WPARAM)heading,TRUE);
    label(current==7?L"Adapter limit now    Wi-Fi 7":current==6?L"Adapter limit now    Wi-Fi 6":L"Adapter limit now    Unknown",56);
    label(L"Network name",97);
    nameBox=widget(L"EDIT",saved.name,22,122,354,31,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,0);
    SendMessageW(nameBox,EM_SETLIMITTEXT,32,0);
    label(L"Password",169);
    passBox=widget(L"EDIT",saved.pass,22,194,354,31,WS_BORDER|WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,0);
    SendMessageW(passBox,EM_SETLIMITTEXT,63,0);
    reveal=widget(L"BUTTON",L"Show password",22,233,260,26,WS_TABSTOP|BS_AUTOCHECKBOX,SHOW);
    widget(L"STATIC",L"Band",22,278,154,23,SS_LEFT,0);
    widget(L"STATIC",L"Security",197,278,179,23,SS_LEFT,0);
    bandBox=combo(22,304,158,L"2.4 GHz",L"5 GHz",L"6 GHz",saved.band-1);
    authBox=combo(197,304,179,L"WPA2",L"WPA2 / WPA3",L"WPA3",saved.auth);
    label(L"Adapter limit on next hot114 boot",350);
    genBox=combo(22,376,354,L"Wi-Fi 7  (original)",L"Wi-Fi 6  (disable Wi-Fi 7)",NULL,saved.gen==6);
    saveBtn=widget(L"BUTTON",L"Save",22,427,83,39,WS_TABSTOP,SAVE);
    startBtn=widget(L"BUTTON",L"Save and start",115,427,165,39,WS_TABSTOP|BS_DEFPUSHBUTTON,GO);
    stopBtn=widget(L"BUTTON",L"Stop",290,427,86,39,WS_TABSTOP,STOP);
    clients=label(L"Hotspot off",487);
    status=widget(L"STATIC",L"Connect cellular first. Leave the Windows hotspot switch off.",22,521,354,70,SS_LEFT|SS_NOPREFIX,0);
    lockUI(0);
}
static LRESULT CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_CLOSE){closing=1;return 0;}
    if(msg==WM_COMMAND){
        if(!busy&&!closing&&HIWORD(w)==BN_CLICKED&&LOWORD(w)>=SAVE&&LOWORD(w)<=SHOW){
            busy=1;handle(LOWORD(w));busy=0;
        }
        return 0;
    }
    if(msg==WM_TIMER&&!busy&&!closing&&ap){
        int was=owned;
        State state=monitor();
        if(was&&!owned){lockUI(0);tell(L"Windows stopped sharing.");}
        WCHAR text[72];
        if(state==TetheringOperationalState_On&&owned&&lastCount!=~0U){
            wsprintfW(text,L"Hotspot on     Connected devices    %u",lastCount);
            SetWindowTextW(clients,text);
        }else SetWindowTextW(clients,owned?L"Checking hotspot...":L"Not sharing from this app");
        return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
void start(void){
    HANDLE mutex=CreateMutexW(NULL,TRUE,L"Local\\ZornHotspot114");
    if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){
        MessageBoxW(NULL,L"Zorn Hotspot is already open.",L"Zorn",MB_OK);ExitProcess(2);
    }
    instance=GetModuleHandleW(NULL);
    if(FAILED(RoInitialize(RO_INIT_MULTITHREADED)))ExitProcess(3);
    static WCHAR logpath[MAX_PATH];
    static const WCHAR tail[]=L"\\ZornHot114.log";
    DWORD used=GetEnvironmentVariableW(L"LOCALAPPDATA",logpath,MAX_PATH);
    if(used && used<=MAX_PATH-sizeof(tail)/sizeof(*tail)){
        for(unsigned i=0;i<sizeof(tail)/sizeof(*tail);i++) logpath[used+i]=tail[i];
        logfile=CreateFileW(logpath,FILE_APPEND_DATA,FILE_SHARE_READ,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    }
    int loaded=loadProfile(&saved);
    if(loaded<0||(!loaded&&!defaults(&saved))){
        MessageBoxW(NULL,L"Could not load your saved profile. No settings were overwritten.",L"Zorn Hotspot",MB_ICONERROR);
        ExitProcess(4);
    }
    current=phy();
    manual=loaded&&current&&current!=(int)saved.gen;
    note("Load profile=%u selected=%u available=%u\r\n",loaded,saved.gen,current);
    WNDCLASSW c={0};c.lpfnWndProc=window;c.hInstance=instance;c.lpszClassName=L"ZornHot114";
    c.hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512));c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
    RegisterClassW(&c);
    DWORD style=WS_CAPTION|WS_MINIMIZEBOX|WS_SYSMENU;
    RECT area={0};SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    int maxW=area.right-area.left,maxH=area.bottom-area.top;
    wide=maxW>maxH*3/2&&maxH<650;
    RECT r;
    int width,height;
    for(;;){
        r.left=r.top=0;r.right=px(wide?784:398);r.bottom=px(wide?348:592);
        AdjustWindowRect(&r,style,FALSE);
        width=r.right-r.left;height=r.bottom-r.top;
        if((width<=maxW&&height<=maxH)||scale<=55)break;
        scale-=5;
    }
    int x=(area.right+area.left-width)/2,y=(area.bottom+area.top-height)/2;
    root=CreateWindowExW(WS_EX_CONTROLPARENT,c.lpszClassName,L"Zorn Hotspot 114",style,x>0?x:0,y>0?y:0,width,height,NULL,NULL,instance,NULL);
    if(!root)ExitProcess(6);
    form();ShowWindow(root,SW_SHOW);
    if(manual)tell(L"Adapter differs from your saved limit. Save to retry.");
    SetTimer(root,1,1000,NULL);
    busy=1;
    busy=0;
    MSG msg;
    while(!closing&&GetMessageW(&msg,NULL,0,0)>0){
        if(!IsDialogMessageW(root,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    busy=1;stopOwned();
    SecureZeroMemory(&saved,sizeof saved);
    SetWindowTextW(passBox,L"");DestroyWindow(root);
    RELEASE(advanced);RELEASE(ap);RoUninitialize();
    if(logfile!=INVALID_HANDLE_VALUE)CloseHandle(logfile);
    ExitProcess(0);
}
