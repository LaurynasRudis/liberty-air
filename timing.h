#pragma once
#include <stddef.h>
// Shared with Clock.cs. Tick fields are 32-bit Windows uptime in ms.
typedef struct {
 volatile LONG updated,pos,len,state,serial,end,active,held,readAt,nonce,files,request,attempts,seek,seekLen,seekAt,seekAck,tunedAt,routeAt,autoResult,blocked,exitDone,pauseEnabled,gameHeld,heartbeat,activity,clockError,audioAt,playTries;
 volatile LONG command,commandAt,commandResult,metadata,showAt,showTitle;
 wchar_t title[96],artist[96];
 volatile LONG switching,output,released,lostOutput;
} ClockData;
_Static_assert(offsetof(ClockData,command)==116 && offsetof(ClockData,title)==140 && offsetof(ClockData,artist)==332,"HUD layout");
_Static_assert(offsetof(ClockData,autoResult)==76,"clock layout");
_Static_assert(offsetof(ClockData,activity)==100,"pause layout");
_Static_assert(offsetof(ClockData,audioAt)==108 && offsetof(ClockData,playTries)==112,"audio feedback layout");
_Static_assert(offsetof(ClockData,switching)==524 && offsetof(ClockData,released)==532 && offsetof(ClockData,lostOutput)==536,"4.0 routing layout");
static ClockData *timing;
static DWORD tuneStart;
static void publishTune(DWORD now,int selected){
 if(!selected){tuneStart=0;timing->tunedAt=0;return;}
 if(!tuneStart)tuneStart=now;
 timing->tunedAt=now-tuneStart>=700?(LONG)now:0;
}
static volatile LONG planMs,planError,planChanges;
static unsigned limitFrames[16],usedFrames[16];
static unsigned char *blank;
static wchar_t tempBase[MAX_PATH];
static HANDLE mapping;
#define MAX_MS 2700000u
#define CYCLE 20480u
#define BLANK_SIZE (CYCLE*705u)
static int setupTiming(const wchar_t *ini){
 wchar_t seed[MAX_PATH],key[80];wcscpy(seed,ini);
 wcscpy(wcsrchr(seed,L'\\')+1,L"LibertyAirSeed.bin");
 FILE *f=_wfopen(seed,L"rb");if(!f)return 0;
 blank=malloc(BLANK_SIZE);
 int ok=blank && fread(blank,1,CYCLE,f)==CYCLE && blank[0]==255 && blank[1]==251;
 fclose(f);if(!ok)return 0;
 for(unsigned j=CYCLE;j<BLANK_SIZE;j+=CYCLE)memcpy(blank+j,blank,CYCLE);
 wchar_t tmp[MAX_PATH];DWORD n=GetTempPathW(MAX_PATH,tmp);if(!n||n>MAX_PATH-64)return 0;
 DWORD pid=GetCurrentProcessId(),nonce=GetTickCount();
 swprintf(tempBase,MAX_PATH,L"%lsLibertyAir22-%lu-%lu-",tmp,pid,nonce);
 swprintf(key,80,L"Local\\LibertyAir22_%lu",pid);
 mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,4096,key);
 if(!mapping||GetLastError()==ERROR_ALREADY_EXISTS)return 0;
 timing=MapViewOfFile(mapping,FILE_MAP_ALL_ACCESS,0,0,4096);
 if(!timing)return 0;
 timing->nonce=nonce;return 1;
}
static unsigned slotLength(DWORD now,DWORD *end){
 if(!timing || !timing->active || source!=1)return 0;
 DWORD stamp=timing->updated,age=now-stamp;
 int state=timing->state,pos=timing->pos,len=timing->len;
 if(!stamp||age>1200||stamp!=(DWORD)timing->updated||(state!=1&&state!=2)||
    pos<0||len<20000||pos>=len||len>3600000)return 0;
 int left=len-pos-(state==1?(int)age:0);
 // GTA primes 2 x 126976 frames plus 4.6s of reserve. Leave a small silent tail.
 unsigned have=(unsigned)head-(unsigned)beginning;
 int lag=have>=441377?10008:(int)(have*1000ull/HZ);
 int duration=left+lag+650;
 if(left<=0||duration<20500||duration>(int)MAX_MS)return 0;
 *end=now+left;return duration;
}
static int makeSlot(wchar_t *path,unsigned ms){
 if(!blank||!ms||ms>MAX_MS)return 0;
 unsigned cycles=ms/1280,rest=ms%1280;
 unsigned frames=(rest*49+1279)/1280;
 DWORD size=cycles*CYCLE;
 for(unsigned k=0;k<frames;k++)size+=417+((blank[size%CYCLE+2]>>1)&1);
 LONG id=InterlockedIncrement(&timing->files);
 swprintf(path,MAX_PATH,L"%ls%ld.mp3",tempBase,id);
 HANDLE h=CreateFileW(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_NEW,FILE_ATTRIBUTE_TEMPORARY,NULL);
 if(h==INVALID_HANDLE_VALUE)return 0;
 DWORD written=0;
 int ok=1;
 while(size){
    DWORD chunk=size>BLANK_SIZE?BLANK_SIZE:size;
    if(!WriteFile(h,blank,chunk,&written,NULL)||written!=chunk){ok=0;break;}
    size-=chunk;
 }
 CloseHandle(h);if(!ok)DeleteFileW(path);return ok;
}
static wchar_t backing[MAX_PATH];
static int prepareBacking(void){
    if(*backing)return 1;
    wchar_t file[MAX_PATH];
    if(!makeSlot(file,MAX_MS))return 0;
    wcscpy(backing,file);
    return 1;
}

