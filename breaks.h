#pragma once
// GTA IV CE 1.2.0.59. Both slots matter during a native crossfade.
static int spoken(const BYTE *v){
    DWORD at=0,length=0;memcpy(&at,v,4);memcpy(&length,v+4,4);
    return v[0xbc8-0x990]==3 && v[0xbcc-0x990]==0 &&
      v[0xbc0-0x990]!=2 && v[0xbc0-0x990]!=0 && at>0 &&
      at<length && length<=300000;
}
static int readRadio(uintptr_t addr,void *v,unsigned n){
    SIZE_T got=0;
    return addr>=65536 && ReadProcessMemory(GetCurrentProcess(),(void*)addr,v,n,&got)&&got==n;
}
static int tuned;
static int talking(void){
    tuned=0;
    uintptr_t base=(uintptr_t)GetModuleHandleW(NULL)-0x400000,table=0;
    static int index=-1;
    BYTE count=0;
    if(!readRadio(base+0x11d74f1,&count,1)||count>128||
       !readRadio(base+0x11d76ac,&table,4)||!table)return 0;
    for(int k=index<0?0:index;k<count;k++){
        uintptr_t st=0;char name[12];
        if(!readRadio(table+4*k,&st,4)||!st||!readRadio(st+0x17fc,name,12)||
           memcmp(name,"INDEPENDENT",12)){
            if(index>=0){index=-1;return 0;}
            continue;
        }
        index=k;
        DWORD state=0,station=0,selected=0;
        tuned=readRadio(base+0x128463c,&state,4)&&state==2 &&
              readRadio(base+0x1284644,&station,4)&&station==(DWORD)k &&
              readRadio(base+0x1284648,&selected,4)&&selected==station;
        BYTE v[0xbcd-0x990];
        int play=-1,next=0,remain=0,ready=0;
        for(int j=0;j<2;j++){
            if(!readRadio(st+0xbd0*j+0x990,v,sizeof v))continue;
            DWORD at,length,trim;
            memcpy(&at,v,4);memcpy(&length,v+4,4);memcpy(&trim,v+0xbbc-0x990,4);
            BYTE phase=v[0xbc8-0x990];
            if(spoken(v)){remain=length-at;continue;}
            if(phase==3 && v[0xbcc-0x990]==1 && v[0xbc0-0x990]==2 && at<MAX_MS+2000){
                play=at;
                if(length<MAX_MS+2000 && trim<60000 && length>at+trim+1000)
                    next=length-at-trim-1000;
            }else if(!phase && v[0xbca-0x990]==1 && !v[0xbcc-0x990] &&
                v[0xbc0-0x990]>2 && length>0 && length<300000)ready=1;
        }
        musicMs=play;untilSpeech=ready && play>=0?next:0;untilMusic=remain;
        cueAt=GetTickCount();
        return remain>0;

    }
    return 0;
}
static volatile LONG freezeInput;
// Keep capture attached across an intentional pause, even before Spotify
// publishes Paused. A dead helper must not suppress discovery forever.
static int holdingCapture(DWORD now){
    return timing && (timing->held || timing->gameHeld || timing->request) &&
           now-(DWORD)timing->heartbeat<4000;
}
static int breakPrimed(int pos,unsigned saved){
    if(pos>=10500)return 1;
    return framesLast==126976 && pos>=6000 && saved>=6*HZ && saved<RING;
}
static int restartAllowed=1;
static int openingAvailable(unsigned back,unsigned have){
    return back<=have && back<RING-12*HZ;
}
static void checkBreak(DWORD now,int on,int speech){
    static DWORD quietAt,started,seekStart,failedAt;
    static LONG lastSong,seekId;
    static int waiting;
    if(!timing)return;
    DWORD age=now-(DWORD)timing->updated;
    int pos=timing->pos,held=timing->held && age<3500;
    if(!on || age>3500 || (protectIntro && timing->len>0 && lastSong!=timing->len)){
        timing->request=0;timing->seek=0;protectIntro=0;freezeInput=0;waiting=0;return;
    }
    unsigned w=(unsigned)head,available=w-(unsigned)beginning;
    if(!speech || !on)releasedEarly=0;
    if(releasedEarly){timing->request=0;freezeInput=held && timing->state==2;return;}
    if(!protectIntro && speech && timing->state==1 && age<950 &&
       pos>=0 && timing->len>pos && (tuned || (timing->readAt && now-(DWORD)timing->readAt<16000))){
        // A small margin accommodates the clock and capture polling intervals.
        unsigned back=(unsigned)((pos+age+100)*441ull/10);
        int buffered=openingAvailable(back,available);
        int seek=(!failedAt || now-failedAt>30000) && tuned && restartAllowed && (!buffered || pos>14000) &&
                 pos>1200 && timing->len-pos>7000;
        if(!seek && ((!buffered && pos>1500) || pos>14000))return;
        if(pos>14000 && timing->len-pos<=7000)return;
        introFrame=w-(buffered?back:(available<back?available:back));
        introEpoch=epoch;lastSong=timing->len;
        started=now;quietAt=now;waiting=seek;
        if(seek){
            seekStart=now;timing->seekLen=lastSong;timing->seekAt=now;
            InterlockedExchange(&timing->seek,++seekId);
        }
        protectIntro=1;
    }
    if(protectIntro==2 && speech){protectIntro=1;quietAt=now;}
    if(protectIntro==1){
        if(speech)quietAt=now;
        if(waiting){
            if(timing->seekAck==seekId && timing->state==1 && pos>=0 &&
               (DWORD)pos<=now-seekStart+500 && age<700){
                unsigned back=(unsigned)(pos+age+100)*HZ/1000;
                unsigned since=(now-seekStart)*HZ/1000;
                introFrame=w-(back<since?back:since);
                waiting=0;
            }else if(!tuned || now-seekStart>2400 || timing->seekAck==-seekId){
                waiting=0;failedAt=now;
                if(!openingAvailable((unsigned)((pos+age+100)*441ull/10),available)){
                    timing->seek=0;timing->request=0;protectIntro=0;return;
                }
            }
            if(!waiting)timing->seek=0;
        }
        if(!waiting && (now-quietAt>=350 || now-started>145000)){
            timing->request=0;protectIntro=2;
        }else if(!waiting && breakPrimed(pos,w-introFrame) && now-started>400 && now-started<140000)
            timing->request=1;
    }else timing->request=0;
    freezeInput=held && timing->state==2;
}
