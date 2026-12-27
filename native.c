#include "input.h"
#include "cable.h"
#include <tlhelp32.h>
#include <shellapi.h>
#include "signal.h"
#include "game.h"
#include "breaks.h"
#include "gameplay.h"
#include "boundary.h"
#include "players.h"
#include "air_menu.h"
static HMODULE mod;
static FILE *logfile;
#define LOG(...) do{if(logfile){fprintf(logfile,__VA_ARGS__);fputc('\n',logfile);fflush(logfile);}}while(0)
static int openSelectedPlayer(void){
    const Player *app=&players[activePlayer];
    if(activePlayer==CUSTOM_PLAYER){
        if(!customAvailable())return 0;
        wchar_t folder[MAX_PATH];wcscpy(folder,customFile);
        wchar_t *last=wcsrchr(folder,L'\\');last[1]=0;
        STARTUPINFOW start={.cb=sizeof(start),.dwFlags=STARTF_USESHOWWINDOW,.wShowWindow=SW_SHOWMINNOACTIVE};
        PROCESS_INFORMATION proc={0};
        wchar_t command[MAX_PATH+3];
        swprintf(command,MAX_PATH+3,L"\"%ls\"",customFile);
        if(!CreateProcessW(customFile,command,NULL,NULL,FALSE,0,NULL,folder,&start,&proc))return 0;
        CloseHandle(proc.hThread);CloseHandle(proc.hProcess);return 1;
    }
    if(activePlayer<=2)
        return (INT_PTR)ShellExecuteW(NULL,L"open",app->launch,NULL,NULL,SW_SHOWMINNOACTIVE)>32;
    wchar_t file[MAX_PATH],key[160]; DWORD size=sizeof(file);
    swprintf(key,160,L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\%ls",app->exe);
    for(int k=0;k<7;k++){
        if(k<4){
            size=sizeof(file);
            DWORD flags=RRF_RT_REG_SZ|((k&1)?0x00020000u:0x00010000u); // WOW32 / WOW64 App Paths
            if(RegGetValueW(k<2?HKEY_LOCAL_MACHINE:HKEY_CURRENT_USER,key,NULL,flags,NULL,file,&size)!=ERROR_SUCCESS)continue;
        }else{
            if(k==6 && activePlayer!=AMAZON_PLAYER && activePlayer!=TIDAL_PLAYER)continue;
            DWORD n=GetEnvironmentVariableW(k==4?L"ProgramW6432":k==5?L"ProgramFiles(x86)":L"LOCALAPPDATA",file,MAX_PATH);
            if(!n || n>=MAX_PATH-1-wcslen(app->launch))continue;
            wcscat(file,L"\\");wcscat(file,app->launch);
        }
        const wchar_t *part=wcsrchr(file,L'\\');
        if(!part || file[1]!=L':' || file[2]!=L'\\'||_wcsicmp(part+1,app->exe)||GetFileAttributesW(file)==INVALID_FILE_ATTRIBUTES)continue;
        if((INT_PTR)ShellExecuteW(NULL,L"open",file,NULL,NULL,SW_SHOWMINNOACTIVE)>32)return 1;
    }
    if(activePlayer==TIDAL_PLAYER){
        HKEY handler;
        if(RegOpenKeyExW(HKEY_CLASSES_ROOT,L"tidal\\shell\\open\\command",0,KEY_READ,&handler)==ERROR_SUCCESS){
            RegCloseKey(handler);
            return (INT_PTR)ShellExecuteW(NULL,L"open",L"tidal://",NULL,NULL,SW_SHOWMINNOACTIVE)>32;
        }
    }
    return 0;
}
static IMMDeviceEnumerator *devices;
// Only accept Player sessions on a non-default endpoint. No whole-device capture.
static DWORD findPlayer(int *same){
    IMMDevice *def=NULL;LPWSTR primary=NULL;IMMDeviceCollection *all=NULL;
    DWORD answer=0;UINT count=0;*same=0;
    if(!devices || FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(devices,eRender,eMultimedia,&def)))return 0;
    IMMDevice_GetId(def,&primary);IMMDevice_Release(def);if(!primary)return 0;
    if(SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(devices,eRender,DEVICE_STATE_ACTIVE,&all))){
        IMMDeviceCollection_GetCount(all,&count);
        for(UINT k=0;k<count;k++){
            IMMDevice *d=NULL;IAudioSessionManager2 *m=NULL;IAudioSessionEnumerator *e=NULL;LPWSTR id=NULL;
            if(FAILED(IMMDeviceCollection_Item(all,k,&d)))continue;
            if(SUCCEEDED(IMMDevice_GetId(d,&id)) &&
               SUCCEEDED(IMMDevice_Activate(d,&IID_IAudioSessionManager2,CLSCTX_ALL,NULL,(void**)&m))){
                if(SUCCEEDED(IAudioSessionManager2_GetSessionEnumerator(m,&e))){
                    int n=0;IAudioSessionEnumerator_GetCount(e,&n);
                    for(int j=0;j<n;j++){
                        IAudioSessionControl *s=NULL;IAudioSessionControl2 *s2=NULL;
                        if(FAILED(IAudioSessionEnumerator_GetSession(e,j,&s)))continue;
                        if(SUCCEEDED(IAudioSessionControl_QueryInterface(s,&IID_IAudioSessionControl2,(void**)&s2))){
                            DWORD pid=0;AudioSessionState st;
                            if(SUCCEEDED(IAudioSessionControl2_GetState(s2,&st)) && st==AudioSessionStateActive &&
                               IAudioSessionControl2_GetProcessId(s2,&pid)==S_OK && pid && playerProcess(pid)){
                                if(!_wcsicmp(id,primary))*same=1;else if(chosenSink(d,id))answer=pid;else *same=1;
                            }
                            IAudioSessionControl2_Release(s2);
                        }
                        IAudioSessionControl_Release(s);
                    }
                    IAudioSessionEnumerator_Release(e);
                }
                IAudioSessionManager2_Release(m);
            }
            CoTaskMemFree(id);IMMDevice_Release(d);
        }
        IMMDeviceCollection_Release(all);
    }
    CoTaskMemFree(primary);return *same?0:answer;
}
static volatile LONG captureGaps;
static HRESULT pump(Input *i,int *signal){
    UINT32 n;BYTE *data;DWORD flags;HRESULT hr;
    while(SUCCEEDED(hr=IAudioCaptureClient_GetNextPacketSize(i->read,&n)) && n){
        hr=IAudioCaptureClient_GetBuffer(i->read,&data,&n,&flags,NULL,NULL);
        if(FAILED(hr))break;
        const Frame *p=flags&AUDCLNT_BUFFERFLAGS_SILENT?NULL:(const Frame*)data;
        if(p)for(UINT j=0;j<n;j++)if(abs(p[j].l)>20 || abs(p[j].r)>20){
            *signal=1;
            if(timing)timing->audioAt=GetTickCount();
            break;
        }
        if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)InterlockedIncrement(&captureGaps);
        if(!freezeInput)pushAudio(p,n);
        hr=IAudioCaptureClient_ReleaseBuffer(i->read,n);
        if(FAILED(hr))break;
    }
    return hr;
}
static HANDLE startHelper(const wchar_t *ini,const wchar_t *helper,int picker){
    wchar_t file[MAX_PATH],cmd[2*MAX_PATH];wcscpy(file,ini);
    wcscpy(wcsrchr(file,L'\\')+1,helper);
    swprintf(cmd,2*MAX_PATH,picker?L"\"%ls\" --pick %lu":L"\"%ls\" %lu",file,GetCurrentProcessId());
    if(!picker && wcscmp(helper,L"LibertyAirScreen.exe"))swprintf(cmd+wcslen(cmd),8,L" %d",activePlayer);
    STARTUPINFOW si={.cb=sizeof(si)};PROCESS_INFORMATION pi={0};
    if(!CreateProcessW(file,cmd,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi))return NULL;
    if(picker)AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);return pi.hProcess;
}
static HANDLE launchHelper(const wchar_t *ini,const wchar_t *helper){
    return startHelper(ini,helper,0);
}
static int pickerDone(DWORD code){
    if(code!=0){
        if(code!=1)InterlockedIncrement(&menuFailures);
        InterlockedExchange(&pickerState,PICK_IDLE);
        return 0;
    }
    // A replacement may have the same ID as the old custom player.
    // Force a complete handoff even in that case.
    InterlockedExchange(&pickerState,PICK_SWITCH);
    return 1;
}
static int pollPicker(const wchar_t *ini,HANDLE *picker){
    if(InterlockedCompareExchange(&pickerState,PICK_OPEN,PICK_REQUESTED)==PICK_REQUESTED){
        *picker=startHelper(ini,L"LibertyAirClock.exe",1);
        LOG("Music app picker started=%d",*picker!=NULL);
        if(!*picker)return pickerDone(2);
    }
    if(!*picker || WaitForSingleObject(*picker,0)!=WAIT_OBJECT_0)return 0;
    DWORD result=2;GetExitCodeProcess(*picker,&result);
    CloseHandle(*picker);*picker=NULL;
    LOG("Music app picker result=%lu (0 saved, 1 cancelled)",result);
    return pickerDone(result);
}
static void adoptPickedPlayer(const wchar_t *ini){
    // Called after the old media clock and routing helper detach.
    int valid=loadCustomPlayer(ini);
    openCustom=valid && GetPrivateProfileIntW(L"Radio",L"OpenCustomApp",0,ini)==1;
    publishCustomName();
    chosenPlayer=CUSTOM_PLAYER;
    if(!valid)InterlockedIncrement(&menuFailures);
    InterlockedExchange(&pickerState,PICK_IDLE);
}
static HANDLE runRouter(const wchar_t *ini){return launchHelper(ini,L"LibertyAirRoute.exe");}
static DWORD WINAPI worker(LPVOID arg){
    (void)arg;
    wchar_t ini[MAX_PATH]={0},path[MAX_PATH];
    DWORD size=GetModuleFileNameW(mod,ini,MAX_PATH);
    if(!size || size>MAX_PATH-35)return 0;
    wchar_t *tail=wcsrchr(ini,L'\\');if(!tail)return 0;
    wcscpy(tail+1,L"LibertyAir2.log");wcscpy(path,ini);
    wcscpy(tail+1,L"LibertyAir2.ini");
    loadSink(ini);
    loadCustomPlayer(ini);
    logfile=_wfopen(path,L"w");
    int live=GetPrivateProfileIntW(L"Radio",L"Live",0,ini)==1;
    openCustom=GetPrivateProfileIntW(L"Radio",L"OpenCustomApp",0,ini)==1;
    openPlayer=GetPrivateProfileIntW(L"Radio",L"OpenMusicApp",GetPrivateProfileIntW(L"Radio",L"OpenSpotify",1,ini),ini)==1;
    int app=GetPrivateProfileIntW(L"Radio",L"MusicApp",0,ini);
    activePlayer=chosenPlayer=validPlayer(app)?app:0;
    initPlayerMenu(activePlayer);
    if(app==CUSTOM_PLAYER && !customFile[0])LOG("Custom player missing. Use Select App in Audio or run Setup.");
    int gain=GetPrivateProfileIntW(L"Radio",L"Level",72,ini);
    if(gain>=0 && gain<=100)level=gain;
    int boost=GetPrivateProfileIntW(L"Radio",L"LiveLevel",160,ini);
    if(boost>=0 && boost<=400)liveLevel=boost;
    source=live?2:0;makeDemo();
    int enabled=GetPrivateProfileIntW(L"Radio",L"SongBreaks",1,ini);
    restartAllowed=GetPrivateProfileIntW(L"Radio",L"RestartAfterBreak",1,ini)==1;
    autoplay=GetPrivateProfileIntW(L"Radio",L"AutoPlay",1,ini)==1;
    int pauseGame=GetPrivateProfileIntW(L"Radio",L"PauseWithGame",1,ini)==1;
    if(setupTiming(ini)){
        timing->pauseEnabled=pauseGame && live;
        timing->blocked=pauseGame && live?LOADING:0;
        if(enabled)prepareBacking();
    }
    useMixer=GetPrivateProfileIntW(L"Radio",L"Mixer",1,ini)==1;
    djMin=GetPrivateProfileIntW(L"Radio",L"BreakMin",3,ini);
    djMax=GetPrivateProfileIntW(L"Radio",L"BreakMax",5,ini);
    if(djMin<1 || djMin>10)djMin=3;
    if(djMax<djMin || djMax>10)djMax=djMin;
    djSeed=GetTickCount();newSet();
    keysOn=GetPrivateProfileIntW(L"Radio",L"KeyboardControls",1,ini);
    padOn=GetPrivateProfileIntW(L"Radio",L"ControllerControls",1,ini);
    hudMs=GetPrivateProfileIntW(L"Radio",L"TitleMs",6500,ini);
    if(hudMs<0 || hudMs>60000)hudMs=6500;
    if(padOn){
        HMODULE xi=LoadLibraryExW(L"xinput1_4.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(xi)padRead=(PadFn)GetProcAddress(xi,"XInputGetState");
    }
    authentic=0;probeRoof=0; // Clean feed. Keep native GTA acoustics.
    rdsMode=GetPrivateProfileIntW(L"Radio",L"RDS",1,ini);
    if(rdsMode<0 || rdsMode>2)rdsMode=1;
    rdsSpeed=GetPrivateProfileIntW(L"Radio",L"RDSStepMs",215,ini);
    if(rdsSpeed<90 || rdsSpeed>650)rdsSpeed=215;
    enableZit=GetPrivateProfileIntW(L"Radio",L"ZiT",0,ini)==1;
    allStations=GetPrivateProfileIntW(L"Radio",L"AllStations",1,ini)==1;
    tagInit(ini);
    screenOn=GetPrivateProfileIntW(L"Radio",L"DigitalScreen",1,ini)==1;
    loadLayout(ini);
    screenMs=hudMs;
    wcscpy(menuPath,ini);
    menuEnabled=GetPrivateProfileIntW(L"Radio",L"NativeMenu",1,ini)==1;
    stereoOpacity=GetPrivateProfileIntW(L"Radio",L"StereoOpacity",70,ini);
    if(stereoOpacity<30 || stereoOpacity>100)stereoOpacity=70;
    int status=installRadio();
    LOG("Native Audio settings=%d (1 ready, 0 off, negative incompatible) path=%s",menuReady,menuRoute==1?"stock":menuRoute==2?"FusionFix":menuRoute==3?"third-party":"unknown");
    LOG("HUD routes (0 unknown, 1 stock, 2 FusionFix, 3 FusionFix relay) draw=%d print=%d text=%d",hudRoute,printRoute,textRoute);
    LOG("Stations=%d captions=%d native_track=%d",stationCount,captionCount,audibleTrack!=NULL);
    LOG("RDS=%ld step=%ld hud_entry=%02x text_entry=%02x ZiT=%d tags=%ld",rdsMode,rdsSpeed,hudEntry,textEntry,zitReady,tagCount);
    LOG("Factory dial layout=%d (1 verified), vehicle audio effects=%d",clockLayout,authentic);
    LOG("Native HUD=%d name=%d keyboard=%d pad=%d DJ range=%ld-%ld",hudHook,textHook,keysOn,padRead!=NULL,djMin,djMax);
    LOG("Liberty Air 4.2.0 | native decoder=%d (1=ready) | Level=%ld LiveLevel=%ld",status,level,liveLevel);
    LOG("Mixer hook=%d (1=installed 0=disabled negative=decoder fallback)",mixHook);
    if(status!=1){if(logfile)fclose(logfile);return 0;}
    CoInitializeEx(NULL,COINIT_MULTITHREADED);
    CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_ALL,&IID_IMMDeviceEnumerator,(void**)&devices);
    HANDLE picker=NULL,router=NULL,clockProc=timing?launchHelper(ini,L"LibertyAirClock.exe"):NULL;
    LOG("Song clock started=%d",clockProc!=NULL);
    HANDLE screenProc=NULL;int screenStatus=0,screenRetries=0;DWORD screenPoll=0;
    if(hudHook && screenOn && hudMs && rdsMode && openDisplay()){
        screenProc=launchHelper(ini,L"LibertyAirScreen.exe");
        LOG("Digital renderer started=%d",screenProc!=NULL);
    }
    if(!screenProc)InterlockedExchange(&digitalFailed,1);
    LONG changes=0,updates=0,seenPlan=0;
    Input i={0};DWORD lastScan=0,lastLog=0,pid=0;
    int old8=0,old9=0,bypass=0,previousMode=-1,lastState=-1,signal=0;
    LONG count=-1,oldOpens=-1;
    for(;;){
        if(screenProc && GetTickCount()-screenPoll>=500){
            screenPoll=GetTickCount();
            if(WaitForSingleObject(screenProc,0)==WAIT_OBJECT_0){
                DWORD code=0;GetExitCodeProcess(screenProc,&code);screenAlive=0;
                InterlockedExchange(&digitalFailed,1);
                LOG("Digital renderer exited=%lu, using native titles",code);
                CloseHandle(screenProc);screenProc=NULL;
            }else if(!screenStatus){
                screenStatus=connectScreen();
                if((screenStatus==-2 || screenStatus==-4) && ++screenRetries<40)screenStatus=0;
                if(screenStatus)LOG("Digital graphics=%d wrapper=%d (1 Present, 2 EndScene, 3 both, negative fallback)",screenStatus,screenWrapper!=0);
                if(screenStatus>0)InterlockedExchange(&screenAlive,1);
                else if(screenStatus<0)InterlockedExchange(&digitalFailed,1);
            }
        }
        static LONG fillsSeen,changesSaved;
        if(menuFills!=fillsSeen || menuEdits!=changesSaved){
            fillsSeen=menuFills;changesSaved=menuEdits;
            LOG("Audio menu page=%ld rows=%ld fills=%ld edits=%ld saves_failed=%ld values=%ld",menuPage,menuRows,fillsSeen,changesSaved,menuFailures,menuValues);
        }
        LONG requested=InterlockedExchange(&pendingRange,0);
        if(requested){
            djMin=requested&255;djMax=requested>>8;
            if(djGoal<djMin || djGoal>djMax)djGoal=djMin;
        }
        DWORD fg=0;GetWindowThreadProcessId(GetForegroundWindow(),&fg);
        int chord=keysOn && hudHook && fg==GetCurrentProcessId() && timing && !timing->blocked &&
            down(VK_CONTROL) && down(VK_SHIFT) && !down(VK_MENU);
        int layout=layoutKeys(ini,GetTickCount(),chord && down(VK_F6),chord && down(VK_F7));
        if(layout)LOG("Screen visible=%ld position=%ld saved=%d",stereoVisible,stereoPosition,layout>0);
        int a=fg==GetCurrentProcessId() && (GetAsyncKeyState(VK_F8)&0x8000);
        int b=fg==GetCurrentProcessId() && (GetAsyncKeyState(VK_F9)&0x8000);
        if(a && !old8){live=!live;bypass=0;}
        if(b && !old9)bypass=!bypass;
        old8=a;old9=b;
        int mode=bypass?2:live;
        DWORD tick=GetTickCount();
        static int changing,opened;
        static DWORD retryAt,clockRetry;
        int picked=!changing && pollPicker(ini,&picker);
        if(!changing && (picked || (!pickerState && chosenPlayer!=activePlayer && tick-playerEdit>=1600))){
            changing=1;
            if(timing)timing->switching=1;
            resetInput();stopInput(&i);pid=0;signal=0;freezeInput=0;
            routeStatus=ROUTE_SWITCH;disarm();mixHold=0;
        }
        if(changing){
            if(clockProc && WaitForSingleObject(clockProc,0)!=WAIT_OBJECT_0){Sleep(35);continue;}
            if(router && timing && !timing->released && WaitForSingleObject(router,0)!=WAIT_OBJECT_0){Sleep(35);continue;}
            if(clockProc)CloseHandle(clockProc);
            if(router)CloseHandle(router);
            clockProc=router=NULL;
            if(pickerState==PICK_SWITCH)adoptPickedPlayer(ini);
            activePlayer=chosenPlayer;
            if(timing){
                timing->updated=timing->state=timing->held=timing->gameHeld=0;
                timing->exitDone=timing->heartbeat=timing->routeAt=timing->audioAt=0;
                timing->command=timing->commandResult=timing->autoResult=timing->tunedAt=0;
                timing->request=timing->seek=timing->seekAck=timing->attempts=0;
                timing->pos=timing->len=timing->activity=timing->playTries=0;
                timing->metadata+=2;timing->showTitle=0;timing->title[0]=timing->artist[0]=0;
                timing->lostOutput=timing->output=timing->released=timing->switching=0;
            }
            tuneStart=0;previousMode=-1;changing=opened=0;clockRetry=retryAt=0;
            routeStatus=ROUTE_CHECK;newSet();
            LOG("Music app changed to %d",activePlayer);
        }
        if(mode!=previousMode){
            resetInput();if(!mode)InterlockedExchange(&source,0);stopInput(&i);pid=0;signal=0;
            lastScan=tick-3000;lastState=-1;previousMode=mode;
            LOG("Mode: %s",mode==0?"native test music":mode==1?"live input":"original game files");
        }
        int playerReady=activePlayer!=CUSTOM_PLAYER || customFile[0];
        if(playerReady && timing && mode==1 && !router && (!retryAt || (LONG)(tick-retryAt)>=0)){
            timing->released=0;
            router=runRouter(ini);retryAt=tick+6000;
            if(!router)timing->output=ROUTE_ERROR;
            LOG("Output helper started=%d profile=%d",router!=NULL,activePlayer);
        }
        if(playerReady && timing && !clockProc && (!clockRetry || (LONG)(tick-clockRetry)>=0)){
            timing->exitDone=0;
            clockProc=launchHelper(ini,L"LibertyAirClock.exe");clockRetry=tick+6000;
        }
        routeStatus=timing?timing->output:ROUTE_ERROR;
        if(chosenPlayer!=activePlayer)routeStatus=ROUTE_SWITCH;
        if(!playerReady)routeStatus=ROUTE_ERROR;
        if(!pickerState && mode==1 && router && (activePlayer==CUSTOM_PLAYER?openCustom:openPlayer) && !opened && chosenPlayer==activePlayer &&
           (routeStatus==ROUTE_WAIT || routeStatus==ROUTE_ON)){
            opened=1;
            if(!selectedProcess()){int started=openSelectedPlayer();LOG("Open player result=%d",started);}
        }
        if(router && WaitForSingleObject(router,0)==WAIT_OBJECT_0){
            DWORD code=0;GetExitCodeProcess(router,&code);
            LOG("Router exited, code %lu",code);CloseHandle(router);router=NULL;
            if(timing){timing->routeAt=0;timing->output=code==11?ROUTE_MISSING:code==12?ROUTE_DEFAULT:ROUTE_ERROR;}
            retryAt=tick+6000;
        }
        if(clockProc && WaitForSingleObject(clockProc,0)==WAIT_OBJECT_0){
            DWORD code=0;GetExitCodeProcess(clockProc,&code);
            LOG("Clock stopped, code=%lu",code);
            CloseHandle(clockProc);clockProc=NULL;
            timing->gameHeld=0;timing->held=0;freezeInput=0;
        }
        DWORD now=GetTickCount();
        static DWORD checked,grace;
        static LONG lastSeek;
        static LONG oldProtect,oldHeld,oldReplays,oldAttempts;
        if(timing){
            timing->active=enabled && mode==1;
            if(now-checked>=65){
                checked=now;
                int speech=talking();
                int reason=pauseGame && mode==1?stableReason(gameReason(now,fg==GetCurrentProcessId()),now):0;
                timing->pauseEnabled=pauseGame && mode==1;
                timing->blocked=reason;
                static LONG clockError;
                if(clockError!=timing->clockError){
                    clockError=timing->clockError;
                    LOG("Windows media clock status=%08lx",(DWORD)clockError);
                }
                static LONG prior=-1,action=0,owned=0,tries=0;static int suspended;
                if(reason!=prior || action!=timing->activity || owned!=timing->gameHeld || tries!=timing->playTries){
                    tries=timing->playTries;
                    owned=timing->gameHeld;
                    prior=reason;action=timing->activity;
                    LOG("Game flags=%d (1=background 2=menu 4=pause 8=cutscene 16=loading) owned=%ld action=%ld play_tries=%ld audio_age=%lu",reason,timing->gameHeld,action,tries,timing->audioAt?now-(DWORD)timing->audioAt:0);
                }
                if(suspended && !reason){
                    grace=now+3000;
                    if(!edge.phase)disarm();
                }
                suspended=reason;
                if(reason)timing->seek=0;
                publishTune(now,!pickerState && !reason && autoplay && mode==1 && tuned && router!=NULL);
                static LONG lastAuto;
                if(lastAuto!=timing->autoResult){
                    lastAuto=timing->autoResult;
                    LOG("First tune: %s",lastAuto==1?"Player Play accepted":lastAuto==2?"already playing or manually paused":lastAuto==3?"waiting for Player Play":"Player Play unavailable");
                }
                if(!reason && !timing->gameHeld){
                    int on=enabled && mode==1 && pid && source==1;
                    if(mixHook==1)updateBoundary(now,on,speech);
                    else checkBreak(now,on,speech);
                }
                LONG beforeGain=liveLevel;
                panel(now,!reason && mode==1 && tuned && fg==GetCurrentProcessId(),speech);
                static DWORD saveAfter;
                if(liveLevel!=beforeGain)saveAfter=now+550;
                if(saveAfter && (LONG)(now-saveAfter)>=0){
                    wchar_t value[16];swprintf(value,16,L"%ld",liveLevel);
                    int saved=WritePrivateProfileStringW(L"Radio",L"LiveLevel",value,ini);
                    LOG("Player gain=%ld saved=%d",liveLevel,saved);
                    saveAfter=0;
                }
                static LONG result;
                if(result!=timing->commandResult){
                    result=timing->commandResult;if(result)LOG("Player command result=%ld",result);
                }
                static LONG changesSeen,wasHolding,returnsSeen;
                if(changesSeen!=edgeChanges || wasHolding!=mixHold || returnsSeen!=edgeReturns){
                    changesSeen=edgeChanges;wasHolding=mixHold;returnsSeen=edgeReturns;
                    LOG("Boundary serial=%ld cue_ms=%ld stream_ms=%ld remaining_ms=%ld hold=%ld speech=%d returns=%ld skips=%ld",cueSerial,cueDuration,musicMs,timing->len-timing->pos,mixHold,speech,edgeReturns,edgeSkips);
                }
                if(!timing->held && (reason || timing->gameHeld))
                    freezeInput=reason && timing->gameHeld && now-(DWORD)timing->heartbeat<4000;
                if(timing->seekAck!=lastSeek){
                    lastSeek=timing->seekAck;LOG("Restart request result %ld",lastSeek);
                }
                if(oldHeld && !timing->held)grace=now+3000;
                if(oldProtect!=protectIntro || oldHeld!=timing->held || oldReplays!=replays || oldAttempts!=timing->attempts){
                    oldProtect=protectIntro;oldHeld=timing->held;oldReplays=replays;oldAttempts=timing->attempts;
                    LOG("Break=%ld held=%ld intros=%ld resume_requests=%ld",oldProtect,oldHeld,oldReplays,oldAttempts);
                }
            }
        }
        if(changes!=revision || updates!=applied){
            changes=revision;updates=applied;
            LOG("Retimes=%ld cue_updates=%ld previous_lead_ms=%ld duration_ms=%ld",changes,updates,originalLead,planMs);
        }
        if(seenPlan!=planChanges){
            seenPlan=planChanges;
            LOG("Slot %ld duration_ms=%ld clock=%ld error=%ld",seenPlan,planMs,timing?timing->state:0,planError);
        }
        if(mode==1 && timing && timing->output!=ROUTE_ON && pid){
            resetInput();stopInput(&i);pid=0;signal=0;
        }
        if(mode==1 && timing && timing->output==ROUTE_ON && !freezeInput && !(pid && holdingCapture(now)) && (!grace || (LONG)(now-grace)>=0) && now-lastScan>(pid?1000:350)){
            lastScan=now;int same=0;DWORD next=playerReady?findPlayer(&same):0;
            int state=next?2:same?1:0;
            if(state!=lastState){
                LOG("%s",next?"Player active on silent output":same?"Player on default output: waiting for cable routing":"Waiting for active Player session");
                lastState=state;
            }
            // Tolerate one missing poll during track switches. Do not retain capture
            // if Player has moved to the default device.
            static int missing=0;
            if(!next && pid && !same && !missing){missing=1;next=pid;}
            else missing=0;
            if(next!=pid){
                resetInput();stopInput(&i);pid=0;signal=0;
                if(next && playerProcess(next)){
                    HRESULT hr=startInput(&i,next);
                    LOG("Windows process loopback: %08lx",(unsigned long)hr);
                    if(SUCCEEDED(hr))pid=next;
                }
            }
        }
        if(i.read){
            int was=signal;HRESULT hr=pump(&i,&signal);
            if(FAILED(hr)){resetInput();stopInput(&i);pid=0;signal=0;}
            else if(!was && signal){LOG("Non-silent feed detected");InterlockedExchange(&source,1);}
        }
        static DWORD displayLog;
        static LONG previousDraws=-1,previousCards=-1,previousReads=-1,previousTags=-1;
        if(now-displayLog>=3000 && (screenDraws!=previousDraws || cards!=previousCards || tagReads!=previousReads ||
           tagCount!=previousTags || (hudVisits && !cards && now-displayLog>15000))){
            displayLog=now;previousCards=cards;previousReads=tagReads;previousTags=tagCount;
            previousDraws=screenDraws;
            if(display)LOG("Factory model=%08lx tier=%ld (0 economy, 1 standard, 2 luxury) clock_minutes=%ld mode=%ld", (DWORD)stereoModel,stereoTier,dialTime,rdsMode);
            if(display)LOG("Digital present=%ld end=%ld request=%ld ready=%ld drawn=%ld errors=%ld",screenPresents,screenEnds,screenSerial,display->ready,screenDraws,screenErrors);
            LOG("RDS visits=%ld passes=%ld drawn=%ld station=%d track=%d tags=%ld reads=%ld write_errors=%ld",hudVisits,gamePasses,cards,lastChannel,broadcastTrack,tagCount,tagReads,tagFailures);
        }
        if(now-lastLog>2000 && (count!=allReads || oldOpens!=allOpens)){
            lastLog=now;count=allReads;oldOpens=allOpens;
            if(authentic)LOG("Receiver quality=%ld interference=%ld damage=%ld",conditions&255,(conditions>>8)&255,(conditions>>16)&255);
            if(timing)LOG("Station selected=%ld titles=%ld hud_frames=%ld names=%ld complete=%d goal=%d",timing->showTitle,timing->metadata/2,cards,names,songsDone,djGoal);
            if(mixHook==1)LOG("Mixer calls=%ld last_voice=%ld left=%ld right=%ld active=%d samples=%ld queue_ms=%ld misses=%ld resets=%ld speech=%ld",mixCalls,voiceSize,mixLeft,mixRight,mixerActive(now),mixSize,mixLag,mixStarve,mixReset,mixHold);
            LOG("opens=%ld reads=%ld bytes=%ld tracks=%ld blocks=%ld supplied=%ld underflows=%ld source=%ld frames=%ld interval_ms=%ld reserve_ms=%ld partial=%ld capture_flags=%ld realigns=%ld padded_ms=%ld target_ms=%ld cue_edges=%ld recycled=%ld table_full=%ld",allOpens,allReads,lastSize,opens,blocks,delivered,misses,source,framesLast,intervalMs,reserveMs,partial,captureGaps,realigns,paddedMs,bufferTarget,cueCount,recycled,fullTable);
        }
        Sleep(i.read?5:35);
    }
}
#ifndef TEST_APP
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID unused){
    (void)unused;
    if(reason==DLL_PROCESS_ATTACH){
        mod=dll;HANDLE h=CreateThread(NULL,0,worker,NULL,0,NULL);if(h)CloseHandle(h);
    }
    return TRUE;
}
#endif

