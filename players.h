#pragma once
// Stable IDs shared with Clock.cs and LibertyAir2.ini. No command lines from the INI.
typedef struct { const wchar_t *label,*exe,*launch; } Player;
#include <wincrypt.h>
#define CUSTOM_PLAYER 8
#define AMAZON_PLAYER 9
#define TIDAL_PLAYER 10
static wchar_t customFile[MAX_PATH],customName[MAX_PATH];
static const Player players[]={
 {L"Spotify",L"Spotify.exe",L"spotify:"},
 {L"Windows Media Player",L"Microsoft.Media.Player.exe",L"shell:AppsFolder\\Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic"},
 {L"Apple Music",L"AppleMusic.exe",L"shell:AppsFolder\\AppleInc.AppleMusicWin_nzyj5cx40ttqa!App"},
 {L"VLC",L"vlc.exe",L"VideoLAN\\VLC\\vlc.exe"},
 {L"WMP Legacy",L"wmplayer.exe",L"Windows Media Player\\wmplayer.exe"},
 {L"foobar2000",L"foobar2000.exe",L"foobar2000\\foobar2000.exe"},
 {L"MusicBee",L"MusicBee.exe",L"MusicBee\\MusicBee.exe"},
 {L"AIMP",L"AIMP.exe",L"AIMP\\AIMP.exe"},
 {L"Custom app",customName,customFile},
 {L"Amazon Music",L"Amazon Music.exe",L"Amazon Music\\Amazon Music.exe"},
 {L"TIDAL",L"TIDAL.exe",L"TIDAL\\TIDAL.exe"}
};
#define PLAYER_COUNT ((int)(sizeof(players)/sizeof(players[0])))
static int activePlayer;
static int customAvailable(void){
    if(!customFile[0])return 0;
    wchar_t root[]={customFile[0],L':',L'\\',0};
    DWORD attr=GetFileAttributesW(customFile);
    return attr!=INVALID_FILE_ATTRIBUTES && !(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
           GetDriveTypeW(root)==DRIVE_FIXED;
}
// Only the local account's picker selection is accepted. No command line or
// shell association is read from the configuration.
static int loadCustomPlayer(const wchar_t *ini){
    wchar_t encoded[2048],full[MAX_PATH];
    BYTE raw[1536];DWORD len=sizeof(raw);
    customFile[0]=customName[0]=0;
    if(!GetPrivateProfileStringW(L"Radio",L"CustomPlayer",L"",encoded,2048,ini) ||
       !CryptStringToBinaryW(encoded,0,CRYPT_STRING_BASE64,raw,&len,NULL,NULL))return 0;
    DATA_BLOB input={len,raw},output={0};
    if(!CryptUnprotectData(&input,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&output))return 0;
    int valid=0;
    if(output.cbData>=24 && output.cbData%2==0 && output.cbData<sizeof(customFile)+8 &&
       !memcmp(output.pbData,L"LA1|",8)){
        unsigned n=(output.cbData-8)/2;
        memcpy(customFile,output.pbData+8,n*2);customFile[n]=0;
        wchar_t *name=wcsrchr(customFile,L'\\');
        DWORD size=GetFullPathNameW(customFile,MAX_PATH,full,NULL);
        if(wcslen(customFile)==n && customFile[1]==L':' && customFile[2]==L'\\' &&
           !wcschr(customFile+2,L':') && !_wcsicmp(customFile+n-4,L".exe") &&
           size==n && !wcscmp(full,customFile) && name && customAvailable()){
            wcscpy(customName,name+1);valid=1;
        }
    }
    LocalFree(output.pbData);
    if(!valid)customFile[0]=0;
    return valid;
}

static int validPlayer(int n){return n>=0 && n<PLAYER_COUNT;}
static inline int parsePlayer(const char *text){
    if(!text || !*text || (text[0]=='0' && text[1]))return -1;
    int id=0;
    for(;*text;text++){
        if(*text<'0'||*text>'9')return -1;
        id=id*10+(*text-'0');
        if(!validPlayer(id))return -1;
    }
    return id;
}
static int playerProcess(DWORD pid){
    DWORD mine=0,other=0;
    if(!pid||!ProcessIdToSessionId(GetCurrentProcessId(),&mine)||!ProcessIdToSessionId(pid,&other)||mine!=other)return 0;
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!p)return 0;
    wchar_t file[1024];DWORD n=1024;
    int ok=QueryFullProcessImageNameW(p,0,file,&n);CloseHandle(p);
    wchar_t *part=ok?wcsrchr(file,L'\\'):NULL;
    if(activePlayer==CUSTOM_PLAYER)return ok && customFile[0] && !_wcsicmp(file,customFile);
    return part && !_wcsicmp(part+1,players[activePlayer].exe);
}
static DWORD selectedProcess(void){
    HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
    if(h==INVALID_HANDLE_VALUE)return 0;
    PROCESSENTRY32W e={.dwSize=sizeof(e)};DWORD pid=0;
    if(Process32FirstW(h,&e))do{
        if(!_wcsicmp(e.szExeFile,players[activePlayer].exe)&&playerProcess(e.th32ProcessID)){
            pid=e.th32ProcessID;break;
        }
    }while(Process32NextW(h,&e));
    CloseHandle(h);return pid;
}
enum { ROUTE_CHECK,ROUTE_READY,ROUTE_WAIT,ROUTE_ON,ROUTE_MISSING,ROUTE_DEFAULT,ROUTE_ERROR,ROUTE_SWITCH };
