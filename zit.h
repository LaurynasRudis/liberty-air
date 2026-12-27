#pragma once
// Single-player ZiT messages carry a 14-bit ID. Only claim the Liberty Air
// range when a fresh query was recorded. No native report for synthetic IDs.
#define FIRST_TAG 9000
#define TAG_CAP 1000
typedef struct {DWORD *result;DWORD argc;DWORD *args;} ScriptCall;
typedef void (__cdecl *ScriptFn)(ScriptCall*);
static ScriptFn askTrack,hasLabel,reportTrack;
static int zitReady;
static volatile LONG enableZit=1;
static volatile LONG tagCount,tagReads,tagFailures;
static DWORD tagKeys[TAG_CAP],pendingThread,pendingAt;
static wchar_t replies[TAG_CAP][112],tagFile[MAX_PATH];
static int pendingTag=-1;
static int labelIndex(const char *s){
    if(!s || strncmp(s,"TM_82_9",7))return -1;
    int n=0;
    for(int i=7;i<10;i++){
        if(s[i]<'0' || s[i]>'9')return -1;
        n=n*10+s[i]-'0';
    }
    return s[10]?-1:n;
}
static void tagInit(const wchar_t *ini){
    if(wcslen(ini)+14>=MAX_PATH)return;
    wcscpy(tagFile,ini);wchar_t *tail=wcsrchr(tagFile,L'\\');
    if(!tail){tagFile[0]=0;return;}
    wcscpy(tail+1,L"LibertyAir.ZiT.dat");
    for(int i=0;i<TAG_CAP;i++){
        char key[16];snprintf(key,sizeof key,"TM_82_%d",FIRST_TAG+i);tagKeys[i]=modelKey(key);
    }
    FILE *f=_wfopen(tagFile,L"rb");if(!f)return;
    while(tagCount<TAG_CAP && fread(replies[tagCount],sizeof replies[0],1,f)==1){
        wchar_t *r=replies[tagCount];
        r[111]=0;
        for(int i=0;r[i];i++)if(r[i]=='~'||r[i]=='%'||r[i]<32)r[i]=' ';
        tagCount++;
    }
    fclose(f);
}
static const wchar_t *tagText(DWORD key){
    LONG n=tagCount;
    for(int i=0;i<n;i++)if(tagKeys[i]==key){
        InterlockedIncrement(&tagReads);return replies[i];
    }
    return NULL;
}
static int makeReply(wchar_t *out){
    if(!timing || !timing->showTitle || timing->blocked || mixHold || source!=1 ||
       timing->state!=1 || GetTickCount()-(DWORD)timing->updated>1300)return 0;
    LONG seq=timing->metadata;
    if(!seq || seq&1)return 0;
    wchar_t artist[41],title[53];
    shortLine(artist,timing->artist,40);shortLine(title,timing->title,52);
    MemoryBarrier();
    if(seq!=timing->metadata || !title[0])return 0;
    swprintf(out,112,L"ZiT! Spotted %ls%ls%ls",artist,*artist?L": ":L"",title);
    return 1;
}
static void __cdecl querySong(ScriptCall *c){
    askTrack(c);
    pendingTag=-1;
    if(!enableZit || !zitReady || !c || !c->result || !mixerActive(GetTickCount()))return;
    wchar_t text[112]={0};
    if(!makeReply(text))return;
    int i=0;while(i<tagCount && wcscmp(text,replies[i]))i++;
    if(i>=TAG_CAP)return;
    if(i==tagCount)memcpy(replies[i],text,sizeof text);
    pendingTag=i;pendingThread=GetCurrentThreadId();pendingAt=GetTickCount();
    *c->result=FIRST_TAG+i;
}
static int pendingMatch(int i){
    return i>=0 && i==pendingTag && pendingThread==GetCurrentThreadId() &&
        GetTickCount()-pendingAt<2500;
}
static void __cdecl checkSongLabel(ScriptCall *c){
    if(zitReady && c && c->result && c->args && c->argc){
        int i=labelIndex((const char*)(uintptr_t)c->args[0]);
        if(i>=0 && (i<tagCount || pendingMatch(i))){*c->result=1;return;}
    }
    hasLabel(c);
}
static void __cdecl sendSong(ScriptCall *c){
    if(zitReady && c && c->args && c->argc && c->args[0]>=FIRST_TAG && c->args[0]<FIRST_TAG+TAG_CAP){
        int i=c->args[0]-FIRST_TAG;
        if(!pendingMatch(i) && i>=tagCount){reportTrack(c);return;}
        if(pendingMatch(i) && i==tagCount){
            // Only persist a confirmed in-game identification, never passive listening.
            FILE *f=_wfopen(tagFile,L"ab");
            if(!f)InterlockedIncrement(&tagFailures);
            else{
                if(fwrite(replies[i],sizeof replies[i],1,f)!=1)InterlockedIncrement(&tagFailures);
                if(fclose(f))InterlockedIncrement(&tagFailures);
            }
            InterlockedIncrement(&tagCount);
        }
        pendingTag=-1;return;
    }
    reportTrack(c);
}
static void installZit(BYTE *base){
    if(!textHook || !*tagFile)return;
    BYTE *ask=base+0x5cbbc0,*exists=base+0x78c4a0,*report=base+0x5cc370;
    if(memcmp(ask,"\xe8\x6b\x11\x00\x00\x8b\x4c\x24\x04",9) ||
       memcmp(exists,"\x56\x8b\x74\x24\x08\x8b\x46\x08",8) ||
       memcmp(report,"\x8b\x44\x24\x04\x8b\x40\x08\xff\x30",9))return;
    zitReady=MH_CreateHook(report,sendSong,(LPVOID*)&reportTrack)==MH_OK &&
        MH_CreateHook(exists,checkSongLabel,(LPVOID*)&hasLabel)==MH_OK &&
        MH_CreateHook(ask,querySong,(LPVOID*)&askTrack)==MH_OK;
}
