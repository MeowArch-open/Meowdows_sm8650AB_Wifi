typedef struct {
    DWORD magic,gen,band,auth;
    WCHAR name[33],pass[64];
} Settings;
#define MAGIC 0x48313134u
static const WCHAR *invalid(const Settings *s){
    if(s->magic!=MAGIC||(s->gen!=6&&s->gen!=7)||s->band<1||s->band>3||s->auth>2)return L"Invalid options";
    if(s->band==3&&s->auth!=2)return L"6 GHz needs WPA3. Choose 5 GHz for WPA2.";
    if(s->name[32]||!s->name[0])return L"Enter a network name (1-32 UTF-8 bytes).";
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s->name,-1,NULL,0,NULL,NULL);
    if(n<2||n>33)return L"Name must fit in 32 UTF-8 bytes.";
    for(unsigned i=0;s->name[i];i++)if(s->name[i]<32||s->name[i]==127)return L"Name contains a control character.";
    if(s->pass[63]||lstrlenW(s->pass)<8)return L"Use 8-63 printable ASCII characters for the password.";
    for(unsigned i=0;s->pass[i];i++)if(s->pass[i]<32||s->pass[i]>126)return L"Use printable ASCII characters for the password.";
    return NULL;
}
static const WCHAR target[]=L"Zorn/Hotspot/114";
static BOOL saveProfile(Settings *s){
    CREDENTIALW c={0};
    c.Type=CRED_TYPE_GENERIC;
    c.TargetName=(WCHAR*)target;
    c.UserName=L"Zorn Hotspot";
    c.Persist=CRED_PERSIST_LOCAL_MACHINE;
    c.CredentialBlob=(BYTE*)s;
    c.CredentialBlobSize=sizeof *s;
    return !invalid(s)&&CredWriteW(&c,0);
}
static int loadProfile(Settings *s){
    PCREDENTIALW c=NULL;
    if(!CredReadW(target,CRED_TYPE_GENERIC,0,&c))
        return GetLastError()==ERROR_NOT_FOUND?0:-1;
    BOOL ok=c->CredentialBlob&&c->CredentialBlobSize==sizeof *s;
    if(ok){
        memcpy(s,c->CredentialBlob,sizeof *s);
        ok=!invalid(s);
    }
    if(c->CredentialBlob)SecureZeroMemory(c->CredentialBlob,c->CredentialBlobSize);
    CredFree(c);
    if(!ok)SecureZeroMemory(s,sizeof *s);
    return ok?1:-1;
}
static int defaults(Settings *s){
    static const WCHAR alphabet[]=L"23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    BYTE random[18];
    if(BCryptGenRandom(NULL,random,sizeof random,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0)return 0;
    s->magic=MAGIC;s->gen=7;s->band=2;s->auth=0;
    for(int i=0;i<16;i++)s->pass[i]=alphabet[random[i]&31];
    s->pass[16]=0;
    wsprintfW(s->name,L"Meow-%02X%02X",random[16],random[17]);
    SecureZeroMemory(random,sizeof random);
    return 1;
}
