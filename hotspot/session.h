// H108 session-only WinRT path. Band, SSID and authentication now come from the saved profile.
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <bcrypt.h>
#include <roapi.h>
#include <windows.networking.networkoperators.h>
#include <windows.networking.connectivity.h>
#include <asyncinfo.h>
#define OP(n) __x_ABI_CWindows_CNetworking_CNetworkOperators_C##n
#define NET(n) __x_ABI_CWindows_CNetworking_CConnectivity_C##n
typedef OP(INetworkOperatorTetheringManager) Manager;
typedef OP(INetworkOperatorTetheringManager2) Manager2;
typedef OP(INetworkOperatorTetheringManagerStatics2) ManagerFactory;
typedef OP(INetworkOperatorTetheringSessionAccessPointConfiguration) Session;
typedef OP(INetworkOperatorTetheringOperationResult) Result;
typedef __FIAsyncOperation_1_Windows__CNetworking__CNetworkOperators__CNetworkOperatorTetheringOperationResult Operation;
typedef NET(INetworkInformationStatics) Network;
typedef NET(IConnectionProfile) Profile;
typedef NET(INetworkAdapter) Adapter;
#include "ids.h"
#include <wincred.h>
#include <shellapi.h>
#include <wlanapi.h>

static int mobile108(unsigned type){return type==243;}
typedef enum OP(TetheringWiFiAuthenticationKind) Auth;

typedef enum OP(TetheringOperationalState) State;
typedef enum OP(TetheringCapability) Capability;
typedef enum OP(TetheringOperationStatus) Outcome;
typedef enum OP(TetheringWiFiBand) Band;
#define RELEASE(x) do{if(x){(x)->lpVtbl->Release(x);x=NULL;}}while(0)
#define TRY(step,expr) do{hr=(expr);if(FAILED(hr)){note(step " error=%08x\r\n",hr,0,0);goto out;}}while(0)
#define SAY(msg) note(msg "\r\n",0,0,0)
static HANDLE logfile=INVALID_HANDLE_VALUE;
static volatile LONG closing;
static BOOL ready;
static Manager *ap;
static Manager2 *advanced;
static DWORD lastState=99,lastCount=99;
static UINT32 owned;
void *memset(void *p,int value,size_t n){
    volatile BYTE *d=p;while(n--)*d++=(BYTE)value;return p;
}
void *memcpy(void *p,const void *s,size_t n){
    volatile BYTE *d=p;const BYTE *x=s;while(n--)*d++=*x++;return p;
}
#include "settings.h"
static Settings saved;
static void waitUi(DWORD ms);
static void note(const char *format,DWORD x,DWORD y,DWORD z){
    char text[448];DWORD written=0;
    int n=wsprintfA(text,format,x,y,z);
    if(logfile!=INVALID_HANDLE_VALUE){
        char time[40];int t=wsprintfA(time,"[H114 %u] ",GetTickCount());
        WriteFile(logfile,time,t,&written,NULL);WriteFile(logfile,text,n,&written,NULL);
        FlushFileBuffers(logfile);
    }
}
static HRESULT factory(PCWSTR type,const IID *id,void **value){
    HSTRING name=NULL;
    HRESULT hr=WindowsCreateString(type,lstrlenW(type),&name);
    if(SUCCEEDED(hr))hr=RoGetActivationFactory(name,id,value);
    WindowsDeleteString(name);return hr;
}
static HRESULT sessionConfig(Session **cfg){
    const WCHAR name[]=L"Windows.Networking.NetworkOperators.NetworkOperatorTetheringSessionAccessPointConfiguration";
    HSTRING nameString=NULL; IInspectable *object=NULL;
    HRESULT hr=WindowsCreateString(name,ARRAYSIZE(name)-1,&nameString);
    if(SUCCEEDED(hr))hr=RoActivateInstance(nameString,&object);
    if(SUCCEEDED(hr))hr=object->lpVtbl->QueryInterface(object,&idSession,(void**)cfg);
    RELEASE(object);WindowsDeleteString(nameString);return hr;
}
static HRESULT getManager(void){
    HRESULT hr;
    Profile *profile=NULL; Adapter *adapter=NULL; Network *net=NULL;
    ManagerFactory *factoryObject=NULL; Manager *manager=NULL; Manager2 *modern=NULL;
    Capability cap=TetheringCapability_DisabledDueToUnknownCause; UINT32 type=0;
    TRY("NetworkInformation",factory(L"Windows.Networking.Connectivity.NetworkInformation",&idNetwork,(void**)&net));
    TRY("Internet profile",net->lpVtbl->GetInternetConnectionProfile(net,&profile));
    if(!profile){SAY("No default internet profile. Connect CMCC first.");hr=E_FAIL;goto out;}
    TRY("Adapter",profile->lpVtbl->get_NetworkAdapter(profile,&adapter));
    if(!adapter){hr=E_FAIL;goto out;}
    TRY("Interface type",adapter->lpVtbl->get_IanaInterfaceType(adapter,&type));
    note("Internet interface type=%u\r\n",type,0,0);
    if(!mobile108(type)){
        SAY("Select cellular as your internet connection before starting.");hr=E_FAIL;goto out;
    }
    TRY("Tethering factory",factory(L"Windows.Networking.NetworkOperators.NetworkOperatorTetheringManager",&idFactory,(void**)&factoryObject));
    TRY("Capability",factoryObject->lpVtbl->GetTetheringCapabilityFromConnectionProfile(factoryObject,profile,&cap));
    note("Sharing capability=%u\r\n",cap,0,0);
    if(cap!=TetheringCapability_Enabled){SAY("Windows has disabled sharing on this connection.");hr=E_ACCESSDENIED;goto out;}
    TRY("CreateFromConnectionProfile",factoryObject->lpVtbl->CreateFromConnectionProfile(factoryObject,profile,&manager));
    TRY("Session interface",manager->lpVtbl->QueryInterface(manager,&idManager2,(void**)&modern));
    RELEASE(advanced);RELEASE(ap);ap=manager;advanced=modern;manager=NULL;modern=NULL;
out:
    RELEASE(manager);RELEASE(modern);RELEASE(adapter);RELEASE(profile);RELEASE(net);RELEASE(factoryObject);
    return hr;
}
static HRESULT complete(Operation *op){
    HRESULT hr=E_FAIL; IAsyncInfo *info=NULL; Result *result=NULL;
    AsyncStatus status=Started; Outcome outcome=TetheringOperationStatus_Unknown;
    DWORD begin=GetTickCount();
    if(!op)return E_POINTER;
    TRY("Operation",op->lpVtbl->QueryInterface(op,&idAsync,(void**)&info));
    for(;;){
        TRY("Poll",info->lpVtbl->get_Status(info,&status));
        if(status!=Started)break;
        if(GetTickCount()-begin>(closing?2500U:35000U)){
            info->lpVtbl->Cancel(info);
            hr=HRESULT_FROM_WIN32(ERROR_TIMEOUT);
            SAY("Timed out. Check Mobile hotspot in Settings before retrying.");
            goto out;
        }
        waitUi(80);
    }
    TRY("Completion",op->lpVtbl->GetResults(op,&result));
    if(!result){hr=E_POINTER;goto out;}
    TRY("Outcome",result->lpVtbl->get_Status(result,&outcome));
    note("Windows result=%u elapsedMs=%u\r\n",outcome,GetTickCount()-begin,0);
    if(outcome!=TetheringOperationStatus_Success)hr=E_FAIL;
out:
    RELEASE(result);RELEASE(info);return hr;
}
static State monitor(void){
    State s=TetheringOperationalState_Unknown;
    UINT32 clients=0;
    if(!ap||FAILED(ap->lpVtbl->get_TetheringOperationalState(ap,&s)))return TetheringOperationalState_Unknown;
    if(s==TetheringOperationalState_Off)owned=0;
    if(s==TetheringOperationalState_On&&FAILED(ap->lpVtbl->get_ClientCount(ap,&clients)))clients=~0U;
    if(lastCount!=clients||lastState!=(DWORD)s){
        note("Hotspot state=%u clients=%u\r\n",s,clients,0);lastCount=clients;lastState=s;
    }
    return s;
}
static int stopOwned(void){
    State state=monitor();
    if(!owned)return 1;
    if(state==TetheringOperationalState_Off)return 1;
    Operation *op=NULL;
    HRESULT hr=ap->lpVtbl->StopTetheringAsync(ap,&op);
    if(SUCCEEDED(hr))hr=complete(op);
    RELEASE(op);
    if(FAILED(hr)){note("Stop error=%08x. Use Settings to turn off the hotspot.\r\n",hr,0,0);return 0;}
    owned=0;
    for(unsigned n=0;n<30&&monitor()!=TetheringOperationalState_Off;n++)waitUi(100);
    return 1;
}
static HRESULT launch(const Settings *s){
    Band band=(Band)s->band;
    Auth kind=(Auth)s->auth;
    HRESULT hr;
    Session *cfg=NULL;Operation *op=NULL;
    boolean supported=0,auth=0;
    HSTRING netname=NULL,pass=NULL;
    if(invalid(s))return E_INVALIDARG;
    if(!stopOwned())return E_FAIL;
    ready=FALSE;
    if(FAILED(hr=getManager()))return hr;
    ready=TRUE;
    if(monitor()!=TetheringOperationalState_Off){
        SAY("Turn off the existing hotspot in Settings first. No changes made.");
        return E_FAIL;
    }
    TRY("Session configuration",sessionConfig(&cfg));
    TRY("Band support",cfg->lpVtbl->IsBandSupported(cfg,band,&supported));
    TRY("Authentication support",cfg->lpVtbl->IsAuthenticationKindSupported(cfg,kind,&auth));
    note("Requested band=%u supported=%u authOK=%u\r\n",band,supported,auth);
    if(!supported||!auth){hr=E_NOTIMPL;goto out;}
    note("Requested auth=%u cap=%u\r\n",kind,s->gen,0);
    TRY("SSID",WindowsCreateString(s->name,lstrlenW(s->name),&netname));
    TRY("Key",WindowsCreateString(s->pass,lstrlenW(s->pass),&pass));
    TRY("Set name",cfg->lpVtbl->put_Ssid(cfg,netname));
    TRY("Set passphrase",cfg->lpVtbl->put_Passphrase(cfg,pass));
    TRY("Set band",cfg->lpVtbl->put_Band(cfg,band));
    TRY("Set authentication",cfg->lpVtbl->put_AuthenticationKind(cfg,kind));
    if(closing){hr=E_ABORT;goto out;}
    TRY("Start",advanced->lpVtbl->StartTetheringAsync(advanced,cfg,&op));
    hr=complete(op);
    if(SUCCEEDED(hr)){
        owned=1;
        SAY("Hotspot started. Leave this window open while sharing.");
        for(unsigned n=0;n<30&&monitor()==TetheringOperationalState_InTransition;n++)waitUi(100);
    }
out:
    WindowsDeleteString(pass);WindowsDeleteString(netname);
    RELEASE(op);RELEASE(cfg);return hr;
}
