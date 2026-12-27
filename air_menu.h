#pragma once
// GTA IV CE 1.2.0.59. Both Audio screens use the same native 22-byte
// frontend options. Only add rows on the menu thread, before a native fill.
typedef struct {
    BYTE action;
    char label[16];
    BYTE rowTag; // CE alignment byte. Keep foreign rows with identical text independent.
    short preference;
    BYTE scaler,display;
} AirOption;
typedef struct { AirOption *data; WORD count,capacity; } AirOptions;
typedef struct { char header[16]; AirOptions options; } AirPage;
_Static_assert(sizeof(AirOption)==22 && offsetof(AirOption,preference)==18,"CE option layout");
_Static_assert(sizeof(AirPage)==24 && sizeof(AirOptions)==8,"CE menu layout");
typedef AirOption* (__thiscall *AppendAirOption)(AirOptions*,int);
typedef int (__cdecl *FillAudio)(int);
typedef const wchar_t* (__cdecl *AudioValue)(int,int,int,int);
typedef BYTE (__cdecl *ScrollAudio)(int,int,int,BYTE*);
static AppendAirOption appendAudio;
static FillAudio previousFill;
static AudioValue previousValue;
static ScrollAudio previousScroll;
static AirPage *audioPages;
static volatile int *currentPage;
static int menuEnabled,menuReady,menuInstance;
static wchar_t menuPath[MAX_PATH];
static volatile LONG autoplay,menuFills,menuEdits,menuFailures,menuValues,menuPage,menuRows,pendingRange;
static DWORD confirmUntil;
static int confirmPage;
static volatile LONG chosenPlayer,openPlayer,openCustom,routeStatus;
static volatile DWORD playerEdit;
enum { LA_VISIBLE,LA_STAY,LA_POS,LA_SIZE,LA_OPACITY,LA_SPEED,LA_GAIN,LA_BREAK,LA_PLAY,LA_ZIT,LA_APP,LA_OPEN,LA_PICK,LA_OUTPUT,LA_RESET,LA_COUNT };
static const char menuNames[LA_COUNT][16]={
    "Liberty Air HUD","Radio Display","Radio Position","Radio Size","Radio Opacity","Scroll Speed",
    "Music Volume","DJ Breaks","Auto Play","ZiT Tagging","Music App","Open Music App","Select App","Output Status","Reset Air Prefs"
};
static const wchar_t *const menuKeys[LA_COUNT]={
    L"ShowRadioScreen",L"RDS",L"StereoPosition",L"StereoScale",L"StereoOpacity",L"RDSStepMs",
    L"LiveLevel",L"BreakMin",L"AutoPlay",L"ZiT",L"MusicApp",L"OpenMusicApp",NULL,NULL,NULL
};
static const int speeds[]={410,300,215,155,100};
static const wchar_t *const speedNames[]={L"Very Slow",L"Slow",L"Normal",L"Fast",L"Very Fast"};
static const int breaksMin[]={1,2,3,5,8},breaksMax[]={1,2,5,7,10};
static const wchar_t *const menuPos[]={L"Lower Right",L"Lower Left",L"Upper Left",L"Upper Right",L"Top Center",L"Bottom Center"};
// Retain a saved older preset for this session without filling the new menu with it.
static int playerOrder[PLAYER_COUNT],baseChoices;
enum { PICK_IDLE,PICK_REQUESTED,PICK_OPEN,PICK_SWITCH };
static volatile LONG pickerState,customPresent;
static DWORD browseAt;
static SRWLOCK labelLock=SRWLOCK_INIT;
static wchar_t customCaption[32];
static void publishCustomName(void){
    // The menu receives a short label only. The worker owns both full paths.
    AcquireSRWLockExclusive(&labelLock);
    size_t len=wcslen(customName);
    if(len>4)len-=4;
    int j=0;
    for(;j<18 && j<(int)len;j++){
        wchar_t c=customName[j];
        customCaption[j]=(c<32 || c==L'~' || c==L'%' || (c>=0xd800 && c<=0xdfff))?L' ':c;
    }
    customCaption[j]=0;
    if(len>18)wcscat(customCaption,L"...");
    if(!customCaption[0])wcscpy(customCaption,L"App missing");
    InterlockedExchange(&customPresent,customFile[0]!=0);
    ReleaseSRWLockExclusive(&labelLock);
}
static int playerCount(void){return baseChoices+(customPresent?1:0);}
static void initPlayerMenu(int saved){
    static const int primary[]={0,2,AMAZON_PLAYER,TIDAL_PLAYER,1,3};
    memcpy(playerOrder,primary,sizeof(primary));baseChoices=sizeof(primary)/sizeof(primary[0]);
    if(saved>=4 && saved<=7)playerOrder[baseChoices++]=saved;
    playerOrder[baseChoices]=CUSTOM_PLAYER;
    publishCustomName();
}
static int nextPlayer(int current,int dir){
    int playerChoices=playerCount();
    for(int j=0;j<playerChoices;j++)if(playerOrder[j]==current)
        return playerOrder[(j+playerChoices+dir)%playerChoices];
    return playerOrder[dir<0?playerChoices-1:0];
}
static int audioPage(int id){return id==7 || id==60;}
static int audioRow(int page,int row){
    if(menuReady!=1 || !audioPage(page) || row<0)return -1;
    AirOptions *a=&audioPages[page].options;
    if(!a->data || row>=a->count || a->count>a->capacity || a->count>50)return -1;
    AirOption *o=a->data+row;
    if(o->action!=1 || o->preference!=0 || o->display!=0 || o->scaler!=2)return -1;
    unsigned id=o->rowTag-0xa0;
    if(id<LA_COUNT && !memcmp(o->label,menuNames[id],16))return (int)id;
    return -1;
}
static int addAudioRows(int page){
    if(!audioPage(page))return 0;
    AirPage *s=audioPages+page;
    AirOptions *a=&s->options;
    if(memcmp(s->header,"MH_AUD",7) || !a->data || a->count<3 || a->count>a->capacity ||
       a->count>32 || a->data[a->count-1].action!=46)return 0;
    int sfx=0,music=0;
    for(int j=0;j<a->count-1;j++){
        if(audioRow(page,j)>=0)return a->count;
        sfx|=!memcmp(a->data[j].label,"MO_SFX",7);
        music|=!memcmp(a->data[j].label,"MO_MUS",7);
    }
    if(!sfx || !music || a->count==32)return 0;
    // At 30 entries (including the end marker) the pause footer clips the
    // last setting. Skip our optional divider before that happens.
    const int spacer = a->count + LA_COUNT + 1 <= 29;
    static const BYTE priority[]={LA_APP,LA_PICK,LA_OPEN,LA_GAIN,LA_VISIBLE,LA_PLAY,LA_BREAK,LA_STAY,
                                  LA_POS,LA_SIZE,LA_OPACITY,LA_SPEED,LA_ZIT,LA_OUTPUT,LA_RESET};
    _Static_assert(sizeof(priority)==LA_COUNT,"Menu priorities");
    int slots=32-a->count;
    AirOption end=a->data[a->count-1];
    for(int j=spacer?-1:0;j<LA_COUNT && j<slots;j++){
        AirOption *last=appendAudio(a,0);
        *last=end;
        AirOption *o=a->data+a->count-2;
        memset(o,0,sizeof(*o));
        if(j<0){o->display=100;continue;}
        int i=slots<LA_COUNT?priority[j]:j;
        o->action=1;o->scaler=2;o->rowTag=0xa0+i;
        memcpy(o->label,menuNames[i],16);
    }
    return a->count;
}
static int __cdecl fillAudio(int menu){
    if(menuReady==1){
        int page=*currentPage;
        if(!audioPage(page) || menuPage!=page)confirmUntil=0;
        if(audioPage(page)){
            menuInstance=menu;menuPage=page;
            menuRows=addAudioRows(page);
            InterlockedIncrement(&menuFills);
        }
    }
    return previousFill(menu);
}
static int closestStep(int value,const int *steps){
    int best=0;
    for(int i=1;i<5;i++)if(abs(steps[i]-value)<abs(steps[best]-value))best=i;
    return best;
}
static int cycleStep(int value,int direction,int count){return (value+direction+count)%count;}
static int limitStep(int value,int lo,int hi){return value<lo?lo:value>hi?hi:value;}
static int resetArmed(void){return confirmUntil && confirmPage==*currentPage && (LONG)(confirmUntil-GetTickCount())>0;}
static const wchar_t *radioSetting(int i){
    static wchar_t values[LA_COUNT][32];
    int lo,hi;
    switch(i){
    case LA_STAY: return rdsMode==2?L"Always On":rdsMode?L"Fade Out":L"Classic";
    case LA_VISIBLE: return stereoVisible?L"On":L"Off";
    case LA_POS: return menuPos[stereoPosition];
    case LA_SIZE: swprintf(values[i],32,L"%ld%%",stereoScale);break;
    case LA_OPACITY: swprintf(values[i],32,L"%ld%%",stereoOpacity);break;
    case LA_SPEED: return speedNames[closestStep(rdsSpeed,speeds)];
    case LA_GAIN: swprintf(values[i],32,L"%ld / 400",liveLevel);break;
    case LA_BREAK:
        {LONG pair=pendingRange;lo=pair?(pair&255):djMin;hi=pair?(pair>>8):djMax;}
        if(lo==hi)swprintf(values[i],32,lo==1?L"Every song":L"%d songs",lo);
        else swprintf(values[i],32,L"%d-%d songs",lo,hi);
        break;
    case LA_PLAY: return autoplay?L"On":L"Off";
    case LA_ZIT: return !zitReady?L"Unavailable":enableZit?L"On":L"Off";
    case LA_APP:
        if(chosenPlayer!=CUSTOM_PLAYER)return players[chosenPlayer].label;
        AcquireSRWLockShared(&labelLock);
        wcscpy(values[i],customCaption);
        ReleaseSRWLockShared(&labelLock);
        break;
    case LA_PICK:return L"Browse .exe >";
    case LA_OPEN:return (chosenPlayer==CUSTOM_PLAYER?openCustom:openPlayer)?L"Auto":L"Manual";
    case LA_OUTPUT:{
        static const wchar_t *states[]={L"Checking",L"Ready",L"Waiting for app",L"Routed",L"No output",L"Check default",L"Check routing",L"Switching"};
        LONG status=routeStatus;return states[status>=0 && status<=ROUTE_SWITCH?status:ROUTE_ERROR];
    }
    case LA_RESET: return resetArmed()?L"Left to reset":L"Defaults";
    default:return NULL;
    }
    return values[i];
}
static const wchar_t* __cdecl showAudio(int menu,int page,int column,int row){
    int id=audioRow(page,row);
    if(id<0)return previousValue(menu,page,column,row);
    InterlockedIncrement(&menuValues);
    return radioSetting(id);
}
static void saveRadioNumber(const wchar_t *key,LONG v){
    wchar_t text[16];swprintf(text,16,L"%ld",v);
    if(!WritePrivateProfileStringW(L"Radio",key,text,menuPath))InterlockedIncrement(&menuFailures);
}
static void applyRadio(int i,int value){
    switch(i){
    case LA_STAY: rdsMode=value;screenStamp=0;break;
    case LA_VISIBLE: stereoVisible=value;screenStamp=0;break;
    case LA_POS: stereoPosition=value;break;
    case LA_SIZE: stereoScale=value;break;
    case LA_OPACITY: stereoOpacity=value;break;
    case LA_SPEED: rdsSpeed=value;break;
    case LA_GAIN: liveLevel=value;break;
    case LA_BREAK:
        saveRadioNumber(L"BreakMin",breaksMin[value]);saveRadioNumber(L"BreakMax",breaksMax[value]);
        InterlockedExchange(&pendingRange,breaksMin[value]|(breaksMax[value]<<8));return;
    case LA_APP: if(!validPlayer(value))return;playerEdit=GetTickCount();chosenPlayer=value;break;
    case LA_OPEN:
        if(chosenPlayer==CUSTOM_PLAYER){openCustom=value;saveRadioNumber(L"OpenCustomApp",value);return;}
        openPlayer=value;break;
    case LA_PLAY: autoplay=value;break;
    case LA_ZIT: enableZit=value;break;
    default:return;
    }
    saveRadioNumber(menuKeys[i],value);
}
static void editRadio(int i,int dir){
    int value;
    if(pickerState!=PICK_IDLE)return;
    if(i!=LA_RESET)confirmUntil=0;
    switch(i){
    case LA_STAY: value=rdsMode==2?1:2;break;
    case LA_VISIBLE: value=!stereoVisible;break;
    case LA_POS: value=cycleStep(stereoPosition,dir,6);break;
    case LA_SIZE: value=limitStep(stereoScale+dir*5,60,110);break;
    case LA_OPACITY: value=limitStep(stereoOpacity+dir*5,30,100);break;
    case LA_SPEED: value=speeds[cycleStep(closestStep(rdsSpeed,speeds),dir,5)];break;
    case LA_GAIN: value=limitStep(liveLevel+dir*20,0,400);break;
    case LA_BREAK:{
        LONG pair=pendingRange;
        value=cycleStep(closestStep(pair?(pair&255):djMin,breaksMin),dir,5);break;
    }
    case LA_APP:value=nextPlayer(chosenPlayer,dir);break;
    case LA_OPEN:value=!(chosenPlayer==CUSTOM_PLAYER?openCustom:openPlayer);break;
    case LA_PICK:
        if(dir>0 && (!browseAt || GetTickCount()-browseAt>=900)){
            browseAt=GetTickCount();
            InterlockedCompareExchange(&pickerState,PICK_REQUESTED,PICK_IDLE);
        }
        return;
    case LA_OUTPUT:return;
    case LA_PLAY:value=!autoplay;break;
    case LA_ZIT:if(!zitReady)return;value=!enableZit;break;
    case LA_RESET:
        if(dir>0){confirmPage=*currentPage;confirmUntil=GetTickCount()+5000;return;}
        if(resetArmed()){
            const int defaults[LA_OPEN+1]={1,1,0,80,70,215,220,2,1,1,0,1};
            for(int j=0;j<=LA_OPEN;j++)applyRadio(j,defaults[j]);
        }
        confirmUntil=0;return;
    default:return;
    }
    applyRadio(i,value);
}
static BYTE __cdecl scrollAudio(int row,int accepted,int direction,BYTE *adjusted){
    if(menuReady!=1)return previousScroll(row,accepted,direction,adjusted);
    int page=*currentPage,id=audioRow(page,row);
    if(id<0){confirmUntil=0;return previousScroll(row,accepted,direction,adjusted);}
    // Let the game apply its usual keyboard, mouse and pad gating and sounds.
    // These options own no GTA preference. Consume the edit before GTA's setter.
    if(previousScroll(row,accepted,direction,adjusted) && direction && page==*currentPage){
        editRadio(id,direction<0?-1:1);
        InterlockedIncrement(&menuEdits);
        previousFill(menuInstance);
    }
    return 0;
}
// MinHook preserves an existing near jump in the trampoline. Chain each
// handler independently, including mixed stock, FusionFix and other mods.
static int menuRoute;
static int menuRedirect(const BYTE *entry){
    if(entry[0]!=0xe9)return 0;
    uintptr_t target=(uintptr_t)entry+5+wordAt((BYTE*)entry+1);
    for(int hop=0;hop<6;hop++){
        MEMORY_BASIC_INFORMATION info;
        BYTE bytes[5];
        if(target-(uintptr_t)entry<5 || !VirtualQuery((void*)target,&info,sizeof(info)) ||
           info.State!=MEM_COMMIT || (info.Protect&PAGE_GUARD) ||
           !(info.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)) ||
           !readRadio(target,bytes,sizeof(bytes)))return 0;
        if(bytes[0]!=0xe9)return 1;
        target+=5+wordAt(bytes+1);
    }
    return 0;
}
static int menuImplementation(const BYTE *fill,const BYTE *scroll,HMODULE fix,DWORD base){
    int originalFill=!memcmp(fill,"\x55\x8b\xec\x83\xe4\xf8\x83\xec\x4c\xa1",10)
       && !memcmp(fill+14,"\x33\xc9\x8d\x04\x40\xba\x84\x00\x00\x00\x0f\xb7\x04\xc5",14)
       && wordAt((BYTE*)fill+28)==base+0x15d33a4;
    int originalScroll=!memcmp(scroll,"\x57\x8b\x7c\x24\x08\x85\xff\x0f\x88\x40\x01\x00\x00\xa1",14)
       && wordAt((BYTE*)scroll+14)==base+0xd60c40
       && !memcmp(scroll+18,"\x8d\x0c\x40\x0f\xb7\x14\xcd",7);
    if(originalFill && originalScroll)return 1;
    if(fix && ownedJump((BYTE*)fill,fix) && ownedJump((BYTE*)scroll,fix))return 2;
    return (originalFill || menuRedirect(fill)) && (originalScroll || menuRedirect(scroll))?3:0;
}
static void installAirMenu(void){
    if(!menuEnabled)return;
    menuReady=-1;
    BYTE *fill=GAME(0x8b5e30),*scroll=GAME(0x8bfe90),*value=GAME(0x8b7fe0);
    HMODULE fix=GetModuleHandleW(L"GTAIV.EFLC.FusionFix.asi");
    menuRoute=menuImplementation(fill,scroll,fix,(DWORD)(uintptr_t)imageBase);
    if(!menuRoute)return;
    if(memcmp(value,"\x8b\x4c\x24\x10\x57\x33\xff\x85\xc9",9)){
        if(!menuRedirect(value))return;
        menuRoute=3;
    }
    if(memcmp(GAME(0x5beed0),"\x56\x8b\xf1\x0f\xb7\x46\x06\x66\x39\x46\x04",11) ||
       wordAt(fill+10)!=(DWORD)(uintptr_t)GAME(0x1160c40) ||
       wordAt(scroll+0x19)!=(DWORD)(uintptr_t)GAME(0x19d33a4) ||
       memcmp(GAME(0x8b60d5),"\xe8\x06\x1f\x00\x00",5))return;
    currentPage=(int*)GAME(0x1160c40);audioPages=(AirPage*)GAME(0x19d3390);
    appendAudio=(AppendAirOption)GAME(0x5beed0);
    menuReady=-2;
    if(MH_CreateHook(value,showAudio,(LPVOID*)&previousValue)!=MH_OK)return;
    if(MH_CreateHook(scroll,scrollAudio,(LPVOID*)&previousScroll)!=MH_OK){
        MH_RemoveHook(value);return;
    }
    if(MH_CreateHook(fill,fillAudio,(LPVOID*)&previousFill)!=MH_OK){
        MH_RemoveHook(scroll);MH_RemoveHook(value);return;
    }
    menuReady=1;
}
