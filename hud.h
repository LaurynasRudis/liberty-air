#pragma once
#include <xinput.h>
#include "surroundings.h"
// Complete Edition 1.2.0.59. Keep the internal station identifier unchanged.
typedef const wchar_t* (__thiscall *TextFn)(void*,unsigned,const char*);
typedef void (__cdecl *HudFn)(int,int,int);
static TextFn getText;
static HudFn drawHud;
static BYTE *imageBase;
static int hudHook,textHook,hudMs=6500,padOn=1,keysOn=1;
#include "rds.h"
static void shortLine(wchar_t*,const wchar_t*,unsigned);
#include "zit.h"
static volatile LONG cards,names;
static const wchar_t* __fastcall airText(void *self,void *unused,unsigned id,const char *label){
    (void)unused;
    if(zitReady && tagCount){const wchar_t *tag=tagText(id);if(tag)return tag;}
    const wchar_t *v=getText(self,id,label);
    if(v && (id==0x0bec79c7 || id==0xd86280c5 || id==0xd7f86873 || id==0xd8338357)){
        if(!wcscmp(v,L"Independence FM")){InterlockedIncrement(&names);return L"Liberty Air";}
        if(!wcscmp(v,L"Independence FM Mode"))return L"Liberty Air Mode";
    }
    return v;
}
static void shortLine(wchar_t *out,const wchar_t *p,unsigned limit){
    unsigned i=0;
    for(;i<limit && p[i];i++)out[i]=p[i]<32 || p[i]=='~' || p[i]=='%'?' ':p[i];
    if(i==limit && p[i])out[i-3]=out[i-2]=out[i-1]='.';
    out[i]=0;
}
#define GAME(addr) (imageBase+((addr)-0x400000))
#define SETINT(addr,x) ((void(__cdecl *)(int))GAME(addr))(x)
#define SETPAIR(addr,x,y) ((void(__cdecl *)(float,float))GAME(addr))(x,y)
static void line(float y,const wchar_t *s,float scale,unsigned rgba){
    SETPAIR(0x924500,scale*.65f,scale);
    SETINT(0x9241f0,rgba);
    ((void(__cdecl *)(float,float,const wchar_t*,int,int))GAME(0x921da0))(.5f,y,s,-1,-1);
}
#include "stations.h"
#include "factory.h"
#include "screen.h"
static volatile LONG airTuned;
// Pending digital frames own this HUD slot too. The song may have started
// minutes before the helper was asked for this particular texture.
static volatile LONG digitalFailed;
static int digitalOwnsHud(void){
    return screenOn && rdsMode && !digitalFailed;
}
static volatile LONG volumeAt,hudVisits,gamePasses;
static int adjustGain(DWORD now,int direction){
    static int held;
    static DWORD repeat;
    if(!direction){held=0;return 0;}
    if(direction==held && (LONG)(now-repeat)<0)return 0;
    repeat=now+(direction==held?160:450);held=direction;
    LONG before=liveLevel,value=before+direction*20;
    if(value<0)value=0;
    if(value>400)value=400;
    InterlockedExchange(&liveLevel,value);
    InterlockedExchange(&volumeAt,(LONG)now);
    return before!=value;
}
static void __cdecl airHud(int viewport,int pass,int gameplay){
    drawHud(viewport,pass,gameplay);
    InterlockedIncrement(&hudVisits);
    if(pass && gameplay)InterlockedIncrement(&gamePasses);
    if(authentic && gameplay && pass && timing && !timing->blocked)sampleVehicle(imageBase);
    if(!gameplay || !pass)return;
    if(!stereoVisible || !timing || !hudMs || timing->blocked ||
       *GAME(0x118dc40) || *GAME(0x11db23d)){screenStamp=0;return;}
    wchar_t title[96],artist[96]={0},scroll[RDS_CELLS+1],header[80]=L"LIBERTY AIR   /   RDS";
    DWORD now=GetTickCount(),at=0;
    if(display && screenAlive && rdsMode)sampleFactory(now);
    DWORD preview=(DWORD)stereoPreview;
    if(preview && now-preview<1650 && display && screenAlive && rdsMode){
        requestPanel(L"LIBERTY AIR",L"",positions[stereoPosition],preview,2);
        return;
    }
    DWORD volumeStamp=volumeAt;
    int volume=volumeStamp && now-volumeStamp<1600;
    if(volume){
        at=volumeStamp;
        swprintf(title,96,L"VOLUME  %ld / 400",liveLevel);
        wcscpy(header,L"LIBERTY AIR");
    }else if(!broadcast(now,header,title,&at)){
        if(!timing->showTitle || !timing->title[0]){
            if(airTuned && rdsMode==2 && display && screenAlive){
                requestPanel(header,L"",L"ON AIR",timing->showAt?timing->showAt:1,0);
            }else screenStamp=0;
            return;
        }
        at=timing->showAt;LONG rev=timing->metadata;
        if(!at || !rev || (rev&1))return;
        shortLine(title,timing->title,rdsMode?90:42);shortLine(artist,timing->artist,rdsMode?90:40);
        MemoryBarrier();
        if(rev!=timing->metadata || !title[0])return;
    }
    DWORD age=now-at;
    if(digitalOwnsHud()){
        if(display && screenAlive)requestPanel(header,artist,title,at,volume);
        return;
    }
    DWORD duration=rdsMode?rdsWindow(scroll,title,artist,age):(DWORD)hudMs;
    if(volume)duration=1600;
    if((volume || rdsMode!=2) && age>=duration)return;
    int index=((int(__cdecl *)(void))GAME(0x91c150))();
    if((unsigned)index>1)return;
    BYTE *details=GAME(0x119bf18)+72*index,backup[72];
    memcpy(backup,details,72);
    unsigned alpha=!volume && age<180?age*255/180:((volume || rdsMode!=2) && duration-age<500?(duration-age)*255/500:255);
    SETINT(0x924190,255);SETINT(0x9241b0,0);SETINT(0x9244e0,1);
    SETINT(0x924390,0);SETINT(0x9244a0,0);
    SETPAIR(0x924610,.08f,.92f);
    SETINT(0x924260,alpha<<24);
    ((void(__cdecl *)(float))GAME(0x924310))(1.4f);
    if(rdsMode){
        line(.154f,header,.265f,(alpha<<24)|0x00fabd71);
        line(.182f,scroll,.375f,(alpha<<24)|0x00ffbf4f);
    }else{
        line(.154f,L"LIBERTY AIR",.295f,(alpha<<24)|0x00ffdd71);
        line(.181f,title,.418f,(alpha<<24)|0xffffff);
        if(artist[0])line(.219f,artist,.325f,(alpha<<24)|0xeeeeee);
    }
    ((void(__cdecl *)(void))GAME(0x923950))();
    memcpy(details,backup,72);
    InterlockedIncrement(&cards);
}
// Original, direct FusionFix detour, or its single near relay.
// Never rewrite FusionFix's relay or skip its text processing.
static int ownedJump(BYTE *entry,HMODULE fix){
    if(!fix || entry[0]!=0xe9)return 0;
    uintptr_t target=(uintptr_t)entry+5+wordAt(entry+1);
    for(int hop=1;hop<=2;hop++){
        HMODULE owner=NULL;
        if(GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)target,&owner))
            return owner==fix?hop+1:0;
        BYTE relay[5];
        if(hop==2 || !readRadio(target,relay,5) || relay[0]!=0xe9)return 0;
        target+=5+wordAt(relay+1);
    }
    return 0;
}
static int compatibleEntry(BYTE *entry,const char *prefix,unsigned len){
    if(!memcmp(entry,prefix,len))return 1;
    return ownedJump(entry,GetModuleHandleW(L"GTAIV.EFLC.FusionFix.asi"));
}
static int textRoute,printRoute,hudRoute;
static BYTE hudEntry,textEntry;
static void installHud(BYTE *base){
    imageBase=base;hudEntry=*GAME(0x8fe950);textEntry=*GAME(0x8c5ae0);
    textRoute=compatibleEntry(GAME(0x8c5ae0),"\x83\xec\x48\xa1",4);
    if(textRoute &&
       !memcmp(GAME(0x8c5bcf),"\xc2\x08\x00",3))
        textHook=MH_CreateHook(GAME(0x8c5ae0),airText,(LPVOID*)&getText)==MH_OK;
    clockLayout=checkDialLayout();
    initStations(base);
    installZit(base);
    hudRoute=compatibleEntry(GAME(0x8fe950),"\x51\x80\x7c\x24\x10\x00",6);
    printRoute=compatibleEntry(GAME(0x921da0),"\x55\x8b\xec\x83\xe4\xf8",6);
    if((hudMs || authentic) && hudRoute && printRoute &&
       !memcmp(GAME(0x923950),"\x56\x57\xe8",3) &&
       !memcmp(GAME(0x924500),"\x83\xec\x08\x56",4))
        hudHook=MH_CreateHook(GAME(0x8fe950),airHud,(LPVOID*)&drawHud)==MH_OK;
}
typedef DWORD (WINAPI *PadFn)(DWORD,XINPUT_STATE*);
static PadFn padRead;
static int padCommand(const XINPUT_GAMEPAD *p){
    if(!(p->wButtons&XINPUT_GAMEPAD_DPAD_DOWN))return 0;
    int x=p->sThumbRX,y=p->sThumbRY;
    if(abs(x)>abs(y))return x>24500?2:x< -24500?1:0;
    return y< -24500?3:0;
}
static int down(int k){return !!(GetAsyncKeyState(k)&0x8000);}
static void panel(DWORD now,int selected,int speech){
    static int previous,shown;
    static LONG revision;
    static DWORD last;
    int cmd=0;
    if(selected && keysOn && down(VK_CONTROL))
        cmd=down(VK_LEFT)?1:down(VK_RIGHT)?2:down(VK_DOWN)?3:0;
    if(selected && !cmd && padRead){
        XINPUT_STATE p;
        if(!padRead(0,&p))cmd=padCommand(&p.Gamepad);
    }
    LONG rev=timing->metadata;
    int visible=selected && !speech && !mixHold;
    airTuned=selected;
    timing->showTitle=visible;
    if(visible && (!shown || (rev && !(rev&1) && rev!=revision))){
        timing->showAt=now;revision=rev;
    }
    int direction=0;
    if(selected && keysOn && down(VK_CONTROL) && !down(VK_MENU))
        direction=(down(VK_OEM_PLUS)||down(VK_ADD))-(down(VK_OEM_MINUS)||down(VK_SUBTRACT));
    adjustGain(now,direction);
    if(visible && cmd && !previous && now-last>350){
        last=now;
        if(!timing->command){
            timing->commandAt=now;timing->commandResult=0;
            InterlockedExchange(&timing->command,cmd);
        }
    }
    shown=visible;previous=cmd;
}
