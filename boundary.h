#pragma once
// Only the capture worker schedules these transitions. The mixer enforces the
// sample cutoff, and the station tick applies the duration to the current slot.
typedef struct {
    DWORD deadline,quiet,stamp;
    unsigned mark,gen,slot;
    int len,phase,spoken,armed;
} Boundary;
static Boundary edge;
static volatile LONG djMin=1,djMax=1;
static int djGoal=1,songsDone;
static unsigned djSeed;
static void newSet(void){
    songsDone=0;djSeed=djSeed*1664525u+1013904223u;
    djGoal=djMin+(int)((djSeed>>8)%(unsigned)(djMax-djMin+1));
}
static volatile LONG edgeChanges,edgeSkips,edgeReturns;
static void disarm(void){
    gateEnabled=0;edge.armed=0;edge.deadline=0;
}
static void updateBoundary(DWORD now,int on,int speech){
    unsigned w=(unsigned)head;
    timing->seek=0;
    freezeInput=timing->held && timing->state==2 && now-(DWORD)timing->heartbeat<4000;
    if(!on || edge.gen!=(unsigned)epoch){
        edge=(Boundary){.gen=(unsigned)epoch};
        mixHold=gateEnabled=cueSerial=timing->request=0;
        if(!on)return;
    }
    DWORD stamp=timing->updated,age=now-stamp;
    int pos=timing->pos,len=timing->len;
    int live=stamp && age<850 && timing->state==1 && len>=20000 && len<=3600000 &&
        pos>=0 && pos<=len+1000 && stamp==(DWORD)timing->updated;
    if(live)pos+=(int)age;
    unsigned slot=(unsigned)timing->serial;
    // A preload, skip or stale timeline must not leave the old song end in force.
    if(!edge.phase && !speech && edge.slot && edge.slot!=slot){
        disarm();cueSerial=0;
    }
    if(!edge.phase && !speech && !live && !timing->held && !timing->blocked &&
       (age>=850 || timing->state!=1)){
        disarm();cueSerial=0;
    }
    int left=len-pos;
    int lag=mixLag>=0 && mixLag<85000?mixLag:250;
    // Changes in the predicted end distinguish seeks/skips from natural rollover.
    if(!edge.phase && edge.deadline && (LONG)(now-edge.deadline)>3500){
        disarm();cueSerial=0;
    }
    int old=edge.deadline?(LONG)(edge.deadline-now):0;
    int rollover=edge.deadline && old-lag<=1200 && old>=-3000 && live &&
        pos<lag+4500 && abs(old-lag+pos)<1200 && left>5000;
    if(!edge.phase && !speech && rollover && !edge.armed){
        songsDone++;disarm();rollover=0;
    }
    if(!edge.phase && !speech && live && edge.deadline && !rollover &&
       abs(left+lag-old)>1800){
        if(lag>500 && w-(unsigned)beginning>=RUNWAY){
            mixIntro=(LONG)(w-RUNWAY);mixEpoch=epoch;InterlockedIncrement(&mixIntroId);
            lag=250;
        }
        disarm();cueSerial=0;edgeSkips++;
    }
    if(!edge.phase && !speech && !rollover && live && left>=0 && musicMs>=0 &&
       mixerActive(now) && slot && !timing->blocked){
        int remain=left+lag;
        // Leave intermediate tracks on the same long stream. Only a natural
        // change near the predicted end counts. Keep room for native EOF.
        if(songsDone+1<djGoal && musicMs+remain<(int)MAX_MS-600000 && !edge.armed){
            edge.deadline=now+remain;edge.slot=slot;edge.len=len;cueSerial=0;
            return;
        }
        if(edge.armed && left>3000)disarm();
        if(!edge.armed || abs(remain-old)>350){
            edge.deadline=now+remain;edge.slot=slot;edge.len=len;
            if(left<=2800){
                edge.mark=w+(unsigned)((long long)left*HZ/1000);
                gateFrame=(LONG)edge.mark;gateEpoch=epoch;gateEnabled=edge.armed=1;
            }
        }
        // Native radio starts the incoming segment about a second early.
        // Leave a quiet guard after the last sample instead of crossfading.
        int target=musicMs+(LONG)(edge.deadline-now)+1450;
        if(target<20000 || target>(int)MAX_MS){cueSerial=0;disarm();}
        else if(
           ((unsigned)cueSerial!=slot || abs(target-cueDuration)>180)){
            cueDuration=target;InterlockedExchange(&cueSerial,(LONG)slot);edgeChanges++;
        }
    }
    if(!edge.phase && !speech && !live && !timing->held && !timing->blocked &&
       edge.deadline && (LONG)(edge.deadline-now)>1000 && age<850 && timing->state==0){
        disarm();cueSerial=0;
    }
    if(!edge.phase && (speech || (edge.armed && (LONG)(now-edge.deadline)>=0))){
        if(!edge.armed || (speech && (LONG)(edge.deadline-now)>180)){
            // Unexpected native speech: save the current position, never seek
            // an already playing song to zero.
            edge.armed=0;
            unsigned back=(unsigned)mixQueue;
            if(back>w-(unsigned)beginning || back>RING-HZ)back=0;
            edge.mark=w-back;
        }
        edge.phase=1;edge.stamp=now;edge.quiet=0;edge.spoken=0;
        mixHold=1;
    }
    if(!edge.phase){timing->request=0;return;}
    if(speech){edge.spoken=1;edge.quiet=now;}
    unsigned saved=w-edge.mark;
    if(edge.armed && edge.spoken && speech && tuned && live && pos>=6000 && pos<16000 &&
       saved>=6*HZ && saved<RING-HZ && untilMusic>3000 && now-edge.stamp<130000)
        timing->request=1;
    if(now-edge.stamp>140000)timing->request=0;
    // Don't release in a brief hole between a DJ link and an ad.
    int clear=edge.spoken?now-edge.quiet>=350:now-edge.stamp>=2200;
    if(!speech && clear){
        if(saved<RING-HZ){
            mixIntro=(LONG)edge.mark;mixEpoch=epoch;InterlockedIncrement(&mixIntroId);
            edgeReturns++;
        }
        if(edge.spoken || edge.armed)newSet();
        timing->request=0;cueSerial=0;disarm();edge.phase=0;mixHold=0;
    }
}

