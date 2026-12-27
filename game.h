#pragma once
// GTA IV CE 1.2.0.59 user-track reader. Wrap only our five placeholder tracks.
#include "timing.h"
#include "minhook-1.3.4/include/MinHook.h"
typedef unsigned char (__thiscall *OpenFn)(void*,const wchar_t*,unsigned,int);
typedef unsigned char (__thiscall *DecodeFn)(void*,short*,short*,unsigned);
static OpenFn originalOpen;
static DecodeFn originalDecode;
// A reader address may never be reused, even for the same placeholder.
// Pin entries during callbacks. Never hold the table lock across GTA calls.
static PVOID volatile readers[16];
static SRWLOCK readerLock=SRWLOCK_INIT;
static unsigned pins[16],touch[16],sequence;
static volatile LONG recycled,fullTable;
static int reserveReader(void *reader,int mine){
    int slot=-1;
    AcquireSRWLockExclusive(&readerLock);
    for(int k=0;k<16;k++){
        if(readers[k]==reader)readers[k]=NULL;
        if(!mine || pins[k])continue;
        if(slot<0 || (readers[slot] && (!readers[k] || sequence-touch[k]>sequence-touch[slot])))slot=k;
    }
    if(slot>=0){
        if(readers[slot])recycled++;
        readers[slot]=NULL;pins[slot]=1;
    }else if(mine)fullTable++;
    ReleaseSRWLockExclusive(&readerLock);
    return slot;
}
static void publishReader(int slot,void *reader){
    AcquireSRWLockExclusive(&readerLock);
    readers[slot]=reader;touch[slot]=++sequence;pins[slot]=0;
    ReleaseSRWLockExclusive(&readerLock);
}
static int pinReader(void *reader){
    if(!reader)return -1;
    int slot=-1;
    AcquireSRWLockExclusive(&readerLock);
    for(int k=0;k<16;k++)if(readers[k]==reader){
        slot=k;pins[k]++;touch[k]=++sequence;break;
    }
    ReleaseSRWLockExclusive(&readerLock);
    return slot;
}
static void releaseReader(int slot){
    AcquireSRWLockExclusive(&readerLock);
    pins[slot]--;
    ReleaseSRWLockExclusive(&readerLock);
}
#include "mixer.h"
#include "follow.h"
#include "hud.h"
static int placeholder(const wchar_t *path){
    if(!path)return 0;
    const wchar_t *name=path;
    for(const wchar_t *p=path;*p;++p)if(*p==L'\\'||*p==L'/')name=p+1;
    return wcslen(name)==18 && !_wcsnicmp(name,L"Liberty Air 0",13) &&
        name[13]>=L'1' && name[13]<=L'5' && !_wcsicmp(name+14,L".mp3");
}
static unsigned char __fastcall onOpen(void *reader,void *unused,const wchar_t *path,unsigned arg,int scan){
    (void)unused;
    InterlockedIncrement(&allOpens);
    int mine=!scan && placeholder(path);
    int slot=reserveReader(reader,mine);
    if(slot<0)return originalOpen(reader,path,arg,scan);
    serials[slot]=InterlockedIncrement(&opens);
    predicted[slot]=0;duration[slot]=0;finished[slot]=0;lastRead[slot]=0;
    limitFrames[slot]=usedFrames[slot]=0;
    DWORD end=0;
    unsigned ms=slotLength(GetTickCount(),&end);
    // Open a full-length silent backing even before autoplay publishes its first timeline.
    if(mixHook==1 && timing && timing->active && source!=0)ms=MAX_MS;
    unsigned char result=0;
    if(ms && prepareBacking()){
        result=originalOpen(reader,backing,arg,scan);
        if(result){
            limitFrames[slot]=(unsigned)((ms-650ull)*HZ/1000);
            predicted[slot]=end;
            setLength(slot,reader,ms);
        }
        else planError=2;
    }else if(ms)planError=1;
    if(!result){ms=0;result=originalOpen(reader,path,arg,scan);}
    if(timing){
        timing->end=ms?end:0;
        InterlockedExchange(&timing->serial,ms?serials[slot]:0);
    }
    publishReader(slot,result?reader:NULL);
    planMs=ms;InterlockedIncrement(&planChanges);
    return result;
}
static unsigned char __fastcall onDecode(void *reader,void *unused,short *a,short *b,unsigned bytes){
    (void)unused;
    int k=pinReader(reader);
    unsigned char result=originalDecode(reader,a,b,bytes);
    InterlockedIncrement(&allReads);
    InterlockedExchange(&lastSize,bytes);
    if(result && k>=0){
        InterlockedIncrement(&blocks);fillWindow(a,b,bytes,usedFrames[k],timing && timing->active && !timing->blocked);
        if(mixHook==1 && bytes==PLANE*4 && a && source!=0){
            markBlock(a);if(b)markBlock(b);
        }
        if(timing && source==1)timing->readAt=GetTickCount();
        if(timing && bytes<=524288 && a){
            unsigned queued=(b?2:1)*(bytes/4)+(unsigned)reserveMs*HZ/1000;
            if(limitFrames[k] && source==1 && mixHook!=1 && !protectIntro)retime(k,reader,GetTickCount(),queued);
            // The native mixer decides when to switch. A predicted end is not
            // sufficient evidence that the game has stopped playing this reader.
            usedFrames[k]+=(b?2:1)*(bytes/4);
        }
    }
    if(k>=0)releaseReader(k);
    return result;
}
static void installAirMenu(void);
static int installRadio(void){
    BYTE *base=(BYTE*)GetModuleHandleW(NULL);
    IMAGE_NT_HEADERS *pe=(void*)(base+((IMAGE_DOS_HEADER*)base)->e_lfanew);
    if(pe->FileHeader.TimeDateStamp!=0x63d3e735 || pe->OptionalHeader.SizeOfImage!=0x1be6400)return -1;
    BYTE *open=base+0x483310,*decode=base+0x483050;
    if(memcmp(open,"\x56\x57\x8b\x7c\x24\x0c\x8b\xf1\x85\xff",10) ||
       memcmp(decode,"\x51\x53\x8b\x5c\x24\x10\x55\x56\x8b\xf1",10))return -2;
    BYTE *tick=base+0x776c90;
    if(timing && (memcmp(tick,"\x81\xec\xa8\x00\x00\x00\x55\x8b",8) ||
       memcmp(base+0x485810,"\x80\x79\x0a\x00\x74\x07\x8b\x81\x28\x00\x02\x00",12)))return -5;
    mp3Table=base+0xa771f8;
    if(MH_Initialize()!=MH_OK)return -3;
    mixHook=installMixer(base);
    installHud(base);
    installAirMenu();
    if(MH_CreateHook(open,onOpen,(LPVOID*)&originalOpen)!=MH_OK ||
       MH_CreateHook(decode,onDecode,(LPVOID*)&originalDecode)!=MH_OK ||
       (timing && MH_CreateHook(tick,onTick,(LPVOID*)&originalTick)!=MH_OK) ||
       MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){MH_Uninitialize();return -4;}
    return 1;
}
