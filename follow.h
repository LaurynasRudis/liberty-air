#pragma once
// Live timing state per reader. Decode and station updates run on different threads.
static volatile LONG duration[16],revision,applied,originalLead;
static DWORD predicted[16],lastRead[16];
static unsigned serials[16];
static int finished[16];
// Allow the native mixer to complete its transition before scheduling a new cue.
static int stalledSlot(int k){
    return limitFrames[k] && usedFrames[k]>=limitFrames[k]+15*HZ &&
        timing && (unsigned)timing->serial==serials[k];
}
static BYTE *mp3Table;
static void *decoderOf(void *reader){
    if(!mp3Table || !reader)return NULL;
    BYTE *decoder=*(BYTE**)reader;
    return decoder && *(BYTE**)decoder==mp3Table ? decoder:NULL;
}
static void setLength(int k,void *reader,unsigned ms){
    BYTE *dec=decoderOf(reader);
    if(dec && ms>=20000 && ms<=MAX_MS){
        LONG *length=(LONG*)(dec+0x20028);
        if(*length>=20000 && *length<=((LONG)MAX_MS+2000))InterlockedExchange(length,ms);
    }
    InterlockedExchange(&duration[k],ms);
}
// A natural rollover occurs near the old end. A skip resets the timeline earlier.
static int retime(int k,void *reader,DWORD now,unsigned queued){
    if(!timing || !timing->active || timing->state!=1 || !duration[k] ||
       (unsigned)timing->serial!=serials[k])return 0;
    DWORD stamp=timing->updated,age=now-stamp;
    int pos=timing->pos,len=timing->len;
    if(!stamp||age>1200||stamp!=(DWORD)timing->updated||pos<0||len<20000||
        pos>=len||len>3600000)return 0;
    int remaining=len-pos-(int)age;
    if(remaining<0)return 0;
    int oldLeft=(LONG)(predicted[k]-now);
    int delta=remaining-oldLeft;
    int gap=(lastRead[k] && now-lastRead[k]>10500) || stalledSlot(k);
    lastRead[k]=now;
    if(!gap && (finished[k] || (oldLeft<=1600 && oldLeft>=-11000 &&
         pos+(int)age<12000 && abs(oldLeft+pos+(int)age)<1800 && delta>4000))){
        finished[k]=1;return 0;
    }
    unsigned long long audio=(unsigned long long)usedFrames[k]+queued+
        (unsigned long long)remaining*HZ/1000;
    if(mixerActive(now) && musicMs>0 && now-(DWORD)cueAt<200 && !mixHold)
        audio=((unsigned long long)musicMs+remaining)*HZ/1000+(unsigned)mixQueue;
    unsigned ms=(unsigned)(audio*1000/HZ)+650;
    if(ms<20000 || ms>MAX_MS || (!gap && abs(delta)<1150 &&
       abs((int)ms-duration[k])<1300))return 0;
    finished[k]=0;
    predicted[k]=now+remaining;
    timing->end=predicted[k];
    limitFrames[k]=(unsigned)audio;
    setLength(k,reader,ms);
    planMs=ms;InterlockedIncrement(&revision);
    return 1;
}
typedef void (__thiscall *TickFn)(void*,DWORD,int);
static TickFn originalTick;
static void adjustStation(BYTE *s){
    if(!timing || !timing->active || s[0xbcc]!=1 || s[0xbc0]!=2 || s[0xbc8]!=3)return;
    BYTE *channel=*(BYTE**)(s+0x98c);
    if(!channel || !*(DWORD*)(channel+0x98))return;
    void *reader=*(void**)(channel+0x94);
    if(!reader)return;
    int k=pinReader(reader);
    if(k>=0){
        LONG ms=duration[k];
        if(mixHook==1 && ms==MAX_MS && (unsigned)cueSerial==serials[k])ms=cueDuration;
        LONG *len=(LONG*)(s+0x994),*trim=(LONG*)(s+0xbbc);
        BYTE *checkedDecoder=decoderOf(reader);
        if(ms<20000||ms>(LONG)MAX_MS||*len<20000||*len>((LONG)MAX_MS+2000)||
          *trim<0||*trim>60000||!checkedDecoder){releaseReader(k);return;}
        if(mixHook==1 && duration[k]==MAX_MS){
            LONG *decoded=(LONG*)(checkedDecoder+0x20028);
            if(*decoded>=20000 && *decoded<=((LONG)MAX_MS+2000) && *decoded!=ms)InterlockedExchange(decoded,ms);
        }
        if(*len!=ms || *trim!=0){
            if(*trim)originalLead=*trim;
            *len=ms;*trim=0;
            InterlockedIncrement(&applied);
        }
        releaseReader(k);
    }
}
static void __fastcall onTick(void *stream,void *unused,DWORD tick,int pause){
    (void)unused;
    adjustStation(stream);
    originalTick(stream,tick,pause);
}
