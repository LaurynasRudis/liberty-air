#include <wchar.h>
#pragma once
// Read names and track captions locally. Never submit a ZiT report for display.
typedef struct {char code[24];wchar_t label[64];} AirStation;
static AirStation stations[64];
static int stationCount,captionCount,allStations=1;
static wchar_t captions[1024][96];
static int (__cdecl *audibleTrack)(void);
static DWORD wordAt(const BYTE *p){DWORD v;memcpy(&v,p,4);return v;}
static const wchar_t *lookupText(BYTE *b,DWORD n,DWORD hash){
    if(n<24 || memcmp(b,"TKEY",4))return NULL;
    DWORD size=wordAt(b+4);
    if(size>n-16 || (size&7) || memcmp(b+8+size,"TDAT",4))return NULL;
    DWORD bytes=wordAt(b+12+size);
    if(bytes>n-16-size)return NULL;
    for(DWORD j=8;j<8+size;j+=8)if(wordAt(b+j+4)==hash){
        DWORD at=wordAt(b+j);
        if(at>=bytes || at&1)return NULL;
        const wchar_t *line=(const wchar_t*)(b+16+size+at);
        return wmemchr(line,0,(bytes-at)/2)?line:NULL;
    }
    return NULL;
}
static void loadStations(const wchar_t *root){
    wchar_t path[MAX_PATH];
    if(wcslen(root)>MAX_PATH-40)return;
    swprintf(path,MAX_PATH,L"%ls\\common\\text\\american.gxt",root);
    FILE *f=_wfopen(path,L"rb");if(!f)return;
    BYTE header[24];BYTE *main=NULL;
    if(fread(header,1,24,f)==24 && !memcmp(header+12,"MAIN",4) &&
       !fseek(f,wordAt(header+20),SEEK_SET)){
        main=malloc(4096*1024);
    }
    DWORD n=main?fread(main,1,4096*1024,f):0;fclose(f);
    if(!main)return;
    swprintf(path,MAX_PATH,L"%ls\\common\\data\\radiohud.dat",root);
    f=_wfopen(path,L"r");
    if(f){
        char row[512],key[32],code[24];
        while(stationCount<64 && fgets(row,sizeof row,f)){
            if(sscanf(row,"%31s %23s",key,code)!=2 || strncmp(key,"RADIO_",6))continue;
            const wchar_t *name=lookupText(main,n,modelKey(key));
            if(!name || !*name)continue;
            AirStation *st=stations+stationCount++;
            strcpy(st->code,code);shortLine(st->label,name,60);
        }
        fclose(f);
    }
    for(int id=2;id<1024;id++){
        char key[24];snprintf(key,sizeof key,"TM_82_%d",id);
        const wchar_t *text=lookupText(main,n,modelKey(key));
        if(!text || _wcsnicmp(text,L"ZiT! Spotted ",13) || !text[13])continue;
        shortLine(captions[id],text+13,90);captionCount++;
    }
    free(main);
}
static void initStations(BYTE *base){
    if(!allStations || !rdsMode || !hudMs)return;
    wchar_t root[MAX_PATH];DWORD n=GetModuleFileNameW(NULL,root,MAX_PATH);
    if(!n || n>=MAX_PATH)return;
    wchar_t *tail=wcsrchr(root,L'\\');if(!tail)return;
    *tail=0;loadStations(root);
    BYTE *q=base+0x5ccd30;
    if(q[0]==0xb9 && wordAt(q+1)==(DWORD)(uintptr_t)(base+0xe845d0) &&
       q[5]==0xe9 && (DWORD)(0x5ccd3a+wordAt(q+6))==0x5a39a0)
        audibleTrack=(int(__cdecl *)(void))q;
}
static int stationByCode(const char *code){
    for(int i=0;i<stationCount;i++)if(!_stricmp(stations[i].code,code))return i;
    return -1;
}
static int selectedStation(void){
    if(locationWord((uintptr_t)GAME(0x128463c))!=2)return -1;
    DWORD id=locationWord((uintptr_t)GAME(0x1284644));
    if(id>=*GAME(0x11d74f1) || id>=128 || id!=locationWord((uintptr_t)GAME(0x1284648)))return -1;
    uintptr_t table=locationWord((uintptr_t)GAME(0x11d76ac));
    uintptr_t entry=locationWord(table+id*4);
    char code[25]={0};
    if(!entry || !readRadio(entry+0x17fc,code,24))return -1;
    return stationByCode(code);
}
static volatile int lastChannel=-1,broadcastTrack;
static DWORD lastPoll,stationAt;
static int broadcast(DWORD now,wchar_t *header,wchar_t *song,DWORD *at){
    if(!stationCount || !allStations || !rdsMode)return 0;
    if(!lastPoll || now-lastPoll>=200){
        lastPoll=now;int channel=selectedStation(),track=0;
        if(channel>=0 && !_stricmp(stations[channel].code,"INDEPENDENT"))channel=-1;
        if(channel>=0 && audibleTrack && channel==lastChannel){
            int id=audibleTrack();
            if(id>=2 && id<1024 && captions[id][0])track=id;
        }
        if(channel!=lastChannel || track!=broadcastTrack)stationAt=now;
        lastChannel=channel;broadcastTrack=track;
    }
    if(lastChannel<0)return 0;
    *at=stationAt;
    if(broadcastTrack){
        swprintf(header,80,L"%ls   /   RDS",stations[lastChannel].label);
        wcscpy(song,captions[broadcastTrack]);
    }else{
        wcscpy(header,L"RDS");wcscpy(song,stations[lastChannel].label);
    }
    return 1;
}
