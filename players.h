#pragma once
// Stable IDs shared with Clock.cs and LibertyAir2.ini. No command lines from the INI.
typedef struct { const wchar_t *label,*exe,*launch; } Player;
static const Player players[]={
 {L"Spotify",L"Spotify.exe",L"spotify:"},
 {L"Media Player",L"Microsoft.Media.Player.exe",L"shell:AppsFolder\\Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic"},
 {L"Apple Music",L"AppleMusic.exe",L"shell:AppsFolder\\AppleInc.AppleMusicWin_nzyj5cx40ttqa!App"},
 {L"VLC",L"vlc.exe",L"VideoLAN\\VLC\\vlc.exe"},
 {L"WMP Legacy",L"wmplayer.exe",L"Windows Media Player\\wmplayer.exe"},
 {L"foobar2000",L"foobar2000.exe",L"foobar2000\\foobar2000.exe"},
 {L"MusicBee",L"MusicBee.exe",L"MusicBee\\MusicBee.exe"},
 {L"AIMP",L"AIMP.exe",L"AIMP\\AIMP.exe"}
};
#define PLAYER_COUNT ((int)(sizeof(players)/sizeof(players[0])))
static int activePlayer;
static int validPlayer(int n){return n>=0 && n<PLAYER_COUNT;}
static int playerProcess(DWORD pid){
    DWORD mine=0,other=0;
    if(!pid||!ProcessIdToSessionId(GetCurrentProcessId(),&mine)||!ProcessIdToSessionId(pid,&other)||mine!=other)return 0;
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!p)return 0;
    wchar_t file[1024];DWORD n=1024;
    int ok=QueryFullProcessImageNameW(p,0,file,&n);CloseHandle(p);
    wchar_t *part=ok?wcsrchr(file,L'\\'):NULL;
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
