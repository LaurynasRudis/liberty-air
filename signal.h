#pragma once
// GTA IV splits each 44.1 kHz stereo block into two planes of signed 16-bit samples.
// One producer (process audio) and one reader (game). Keep a reserve for early reads. Only recent frames
// of live feed are used after a retune or long pause.
#define HZ 44100
#define RING 4194304u
typedef struct {short l,r;} Frame;
static Frame ring[RING];
static volatile LONG head,source,level=72,blocks,opens,misses,delivered,busy;
static volatile LONG epoch,beginning,allOpens,allReads,lastSize;
static unsigned cursor,played,seenEpoch;
static volatile LONG protectIntro,introEpoch,replays;
static volatile unsigned introFrame;
static int playingSaved;
static volatile LONG bufferTarget;
static unsigned targetFrames(unsigned n,int twice,unsigned available){
    if(n<16384)return HZ/6;
    if(twice)return HZ*425/100; // two early reads plus a 125ms burst
    // Keep extra headroom on reconnect. A running source can use the shorter path.
    return available<n+HZ*2?HZ*165/100:HZ*11/10;
}
static void resetInput(void){
    InterlockedExchange(&protectIntro,0);
    InterlockedExchange(&source,2);
    InterlockedExchange(&beginning,head);
    InterlockedIncrement(&epoch);
}
static int usingLive,prebuffer=1;
static DWORD previous;
static volatile LONG reserveMs,partial,realigns,paddedMs;
static unsigned lastTrack;
static void pushAudio(const Frame *pcm,UINT n){
    if(n>RING/2)return;
    unsigned w=(unsigned)head;
    for(UINT i=0;i<n;++i)ring[(w+i)&(RING-1)]=pcm?pcm[i]:(Frame){0,0};
    InterlockedExchange(&head,(LONG)(w+n));
}
// Precomputed mono pluck loop, centered so any spatial shift is from the game.
#define STEP 7350
#define LOOP (STEP*64)
static short riff[LOOP];
static void makeDemo(void){
    static const int chords[4][5]={{38,57,60,65,69},{34,53,57,62,65},{41,60,64,69,72},{36,55,58,62,67}};
    static const int melody[]={1,3,2,4,3,2,1,2};
    unsigned rng=33;
    for(int beat=0;beat<64;beat++){
        const int *c=chords[beat/16];
        double w[5];for(int k=0;k<5;k++)w[k]=6.28318530718*440*pow(2,(c[k]-69)/12.);
        for(int i=0;i<STEP;i++){
            double t=i/(double)HZ,u=((beat%16)*STEP+i)/(double)HZ;
            double v=0;
            for(int j=1;j<5;j++)v+=.044*sin(w[j]*u)*exp(-1.25*u)*fmin(1,u*22);
            double b=((beat%4)*STEP+i)/(double)HZ;
            v+=.125*sin(w[0]*b)*exp(-5*b)*fmin(1,b*65);
            double m=((beat%2)*STEP+i)/(double)HZ;
            v+=.092*sin(2*w[melody[(beat/2)%8]]*m)*exp(-10*m)*fmin(1,m*140);
            rng=rng*1664525u+1013904223u;
            double noise=(int32_t)rng/2147483648.;
            if(beat%8==4)v+=.08*noise*exp(-32*t);
            if(beat%2==0)v+=.024*noise*exp(-95*t);
            if(beat%8==0 || beat%8==6)v+=.14*sin(305*t+5*(1-exp(-70*t)))*exp(-22*t);
            riff[beat*STEP+i]=(short)(30000*tanh(5*v*fmin(1,(2.666666667-u)*45)));
        }
    }
}
static volatile LONG liveLevel=160,intervalMs,framesLast;
static short boosted(short sample,int gain){
    int v=(int)sample*gain/100;
    int a=abs(v);
    if(a<=24000)return (short)v;
    int over=a-24000;
    int out=24000+8500*over/(8500+over);
    return (short)(v<0?-out:out);
}
static volatile LONG musicMs,untilSpeech,untilMusic,cueAt,cueCount,releasedEarly;
static int blockWindow(unsigned used,unsigned count,DWORD now,unsigned *front,unsigned *stop){
    *front=0;*stop=count;
    if(!cueAt || now-(DWORD)cueAt>200 || !count)return 0;
    int lead=(int)(used*1000ull/HZ)-musicMs;
    if(lead<0 || lead>6500)lead=2600;
    int finish=untilMusic, start=untilSpeech;
    if(finish>0){
        int offset=finish-lead;
        unsigned delay=offset>0?(unsigned)offset*HZ/1000:0;
        *front=delay<count?delay:count;
        return 2;
    }
    if(start>0 && start<8000){
        int offset=start-lead;
        unsigned at=offset>0?(unsigned)offset*HZ/1000:0;
        if(at<count){*stop=at;return 1;}
    }
    return 0;
}
static void fillWindow(short *a,short *b,unsigned bytes,unsigned used,int timed){
    if(!a || !bytes || (bytes&3) || bytes>524288 || InterlockedCompareExchange(&busy,1,0))return;
    int mode=source;
    unsigned n=bytes/4, total=b?2*n:n;
    DWORD now=GetTickCount();
    unsigned w=(unsigned)InterlockedCompareExchange(&head,0,0);
    unsigned current=(unsigned)epoch;
    unsigned track=(unsigned)opens;
    int fresh=current!=seenEpoch || mode!=usingLive;
    if(fresh || track!=lastTrack || now-previous>10500)playingSaved=0;
    if(fresh || track!=lastTrack || now-previous>10500 ||
       w-cursor>total+(playingSaved?80:11)*HZ)prebuffer=1;
    seenEpoch=current;lastTrack=track;
    InterlockedExchange(&intervalMs,now-previous);
    InterlockedExchange(&framesLast,total);
    previous=now;usingLive=mode;
    unsigned pad=0;int justRestored=0;
    unsigned stop=total;
    if(mode==1){
        unsigned front=0;
        int window=timed?blockWindow(used,total,now,&front,&stop):0;
        if(window==1)InterlockedIncrement(&cueCount);
        if(window==2 && front<total && protectIntro==1 && introEpoch==epoch &&
           InterlockedCompareExchange(&protectIntro,2,1)==1){
            InterlockedExchange(&releasedEarly,1);
            InterlockedIncrement(&cueCount);
        }
        if(window==2 && (protectIntro || !releasedEarly))pad=front;
        if(protectIntro==1 && introEpoch==epoch){
            memset(a,0,bytes);if(b)memset(b,0,bytes);
            goto done;
        }
        if(InterlockedCompareExchange(&protectIntro,0,2)==2 &&
           introEpoch==epoch && w-introFrame<RING-HZ){
            cursor=introFrame;playingSaved=1;justRestored=1;prebuffer=0;
            InterlockedIncrement(&replays);
        }
        // A new track can request a double block then another block just 125ms later.
        // Leave extra audio queued on those starts. Normal reads keep a continuous cursor.
        unsigned reserve=targetFrames(n,b!=NULL,w-(unsigned)beginning);
        bufferTarget=reserve*1000/HZ;
        if(prebuffer){
            InterlockedIncrement(&realigns);
            unsigned have=w-(unsigned)beginning;
            unsigned want=total+reserve;
            if(have<want){
                want=have;
                // After a reconnect, let the first block start later instead of
                // exhausting all samples and causing repeated gaps in the song.
                if(n>=16384 && have){
                    unsigned keep=have<reserve?have:reserve;
                    if(have-keep<total)pad=total-(have-keep);
                }
            }
            cursor=w-want;
            prebuffer=0;
        }
        unsigned ready=w-cursor;
        // Preserve the very first frame even when a short break ends before
        // the decoder can fill a whole block. Pad the front once, never the intro.
        if(justRestored && ready<total+reserve){
            unsigned keep=ready<reserve?ready:reserve;
            if(total+keep-ready>pad)pad=total+keep-ready;
        }
        if(ready+pad<total){
            // Preserve all available samples. Never rewind into previously played music.
            pad=total-ready;
            if(!ready){prebuffer=1;InterlockedIncrement(&misses);reserveMs=0;goto done;}
            InterlockedIncrement(&partial);
        }
        if(pad)InterlockedExchangeAdd(&paddedMs,(LONG)(pad*1000/HZ));
        reserveMs=(LONG)((ready+pad-total)*1000/HZ);
    }
    if(mode!=0 && mode!=1)goto done;
    for(int j=0;j<(b?2:1);j++){
        short *l=j?b:a,*r=l+n;
        for(unsigned i=0;i<n;i++){
            Frame x;
            if(mode==0){
                short y=riff[played++];if(played==LOOP)played=0;
                x=(Frame){y,y};
            }else {
                if(pad){--pad;l[i]=r[i]=0;continue;}
                unsigned at=j*n+i;
                if(at>=stop){l[i]=r[i]=0;continue;}
                x=ring[(cursor++)&(RING-1)];
                if(stop<total && stop-at<882){
                    x.l=(int)x.l*(int)(stop-at)/882;
                    x.r=(int)x.r*(int)(stop-at)/882;
                }
                l[i]=boosted(x.l,liveLevel);
                r[i]=boosted(x.r,liveLevel);
                continue;
            }
            l[i]=(short)((int)x.l*level/100);
            r[i]=(short)((int)x.r*level/100);
        }
    }
    InterlockedIncrement(&delivered);
done:
    InterlockedExchange(&busy,0);
}
#ifdef TEST_APP
static void fill(short *a,short *b,unsigned bytes){fillWindow(a,b,bytes,0,0);}
#endif
