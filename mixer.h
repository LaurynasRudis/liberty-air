#pragma once
#include "receiver.h"
// GTA IV CE PCM voice conversion, after the voice scratch copy, before resampling.
// A copied block has no stable pointer. Encode sequence, plane and offset in
// the two low bits of each 32 samples. Original decoder audio stays usable.
typedef void (__thiscall *ConvertFn)(void*,float*,const short*,unsigned);
static ConvertFn originalConvert;
static int useMixer,mixHook;
static volatile LONG tagSequence,mixCalls,mixLeft,mixRight,mixSize,mixLag,mixStarve,mixReset,mixGuard;
static volatile LONG mixLAt,mixRAt,voiceSize;
static volatile LONG mixAt,mixQueue,mixHold,mixIntro,mixEpoch,mixIntroId;
static volatile LONG gateFrame,gateEpoch,gateEnabled,cueSerial,cueDuration;
static unsigned mixKey=0x9b2ef071u;
#define MAGIC 0xb71e35c9u
#define PLANE 126976u
#define RUNWAY 11025u
static void markPlane(short *p,unsigned code){
    for(unsigned i=0;i<PLANE;i+=32){
        unsigned meta=(code|(i>>4))^mixKey;
        for(unsigned j=0;j<16;j++){
            p[i+j]=(short)((p[i+j]&~3)|((MAGIC>>(2*j))&3));
            p[i+j+16]=(short)((p[i+j+16]&~3)|((meta>>(2*j))&3));
        }
    }
}
static void markBlock(short *p){
    unsigned code=(unsigned)InterlockedIncrement(&tagSequence)<<13;
    markPlane(p,code);markPlane(p+PLANE,code|1);
}
static unsigned readTag(const short *p){
    unsigned v=0;
    for(int j=15;j>=0;j--)v=(v<<2)|(p[j]&3);
    return v;
}
static int identify(const short *p,unsigned n,unsigned *frame,unsigned *side){
    if(n<63 || n>4096 || !tagSequence)return 0;
    unsigned bits=readTag(p);
    for(unsigned i=0;i<32;i++){
        if(bits==MAGIC){
            unsigned meta=readTag(p+i+16)^mixKey;
            unsigned seq=meta>>13,at=((meta>>1)&4095u)*32;
            if((((unsigned)tagSequence-seq)&0x7ffff)>24 || at>=PLANE)return 0;
            if(i+64<=n && at+32<PLANE &&
               (readTag(p+i+32)!=MAGIC || readTag(p+i+48)!=((meta+2)^mixKey)))return 0;
            *side=meta&1;
            *frame=seq*PLANE+at-i;
            return 1;
        }
        bits=(bits>>2)|((unsigned)(p[i+16]&3)<<30);
    }
    return 0;
}
static int mixerActive(DWORD now){
    return mixHook==1 && mixAt && now-(DWORD)mixAt<450 && now-(DWORD)mixLAt<450 && now-(DWORD)mixRAt<450 && mixLeft && mixRight;
}
static void mixVoice(float *dst,const short *pcm,unsigned n,DWORD now){
    unsigned f,side;
    if(!identify(pcm,n,&f,&side) || source!=1 || InterlockedCompareExchange(&mixGuard,1,0))return;
    static unsigned origin,last,gen,seenIntro;
    static DWORD stamp;
    static int saved;
    if(side){mixRight++;mixRAt=now;}else{mixLeft++;mixLAt=now;}
    mixSize=n;
    unsigned w=(unsigned)head,have=w-(unsigned)beginning;
    int muted=mixHold || (timing && (timing->blocked || (timing->gameHeld && now-(DWORD)timing->heartbeat<4000)));
    unsigned id=(unsigned)mixIntroId;
    int resume=id!=seenIntro && mixEpoch==epoch && w-(unsigned)mixIntro<RING-HZ;
    if(muted){
        memset(dst,0,n*sizeof(float));stamp=0;
        goto out;
    }
    if(resume){
        origin=(unsigned)mixIntro-f;saved=1;seenIntro=id;
    }else if(!stamp || now-stamp>500 || gen!=(unsigned)epoch ||
             (unsigned)(f-last+8192)>16384 || w-(origin+f)> (saved?RING-HZ:HZ)){
        unsigned delay=have<RUNWAY?have:RUNWAY;
        origin=w-delay-f;saved=0;mixReset++;seenIntro=id;
    }
    stamp=now;last=f;gen=(unsigned)epoch;
    unsigned pos=origin+f,ready=w-pos;
    if(ready<n || ready>RING-HZ){
        memset(dst,0,n*sizeof(float));mixStarve++;stamp=0;
        goto out;
    }
    mixQueue=ready;mixLag=(LONG)(ready*1000ull/HZ);
    int gain=liveLevel;
    if(authentic)receiverBlock(pos,n,gain);
    LONG cut=gateEnabled && gateEpoch==epoch?(LONG)((unsigned)gateFrame-pos):INT_MAX;
    for(unsigned i=0;i<n;i++){
        if(cut<=(LONG)i){dst[i]=0;continue;}
        if(authentic){
            Pair x=recent[(pos+i)&(RECENT-1)];dst[i]=side?x.r:x.l;
        }else{
            Frame x=ring[(pos+i)&(RING-1)];
            dst[i]=boosted(side?x.r:x.l,gain)*(1.f/32767.f);
        }
        if(cut-(LONG)i<441)dst[i]*=(cut-(LONG)i)/441.f;
    }
out:
    mixAt=now;
    InterlockedExchange(&mixGuard,0);
}
static void __fastcall onConvert(void *voice,void *unused,float *dst,const short *pcm,unsigned n){
    (void)unused;
    originalConvert(voice,dst,pcm,n);
    if(mixHook!=1 || !dst || !pcm || source!=1)return;
    voiceSize=n;InterlockedIncrement(&mixCalls);
    mixVoice(dst,pcm,n,GetTickCount());
}
static int installMixer(BYTE *base){
    if(!useMixer)return 0;
    BYTE *fn=base+0x483bd0;
    if(memcmp(fn,"\x83\xec\x08\x8b\x4c\x24\x14\x0f\x28\x15",10) ||
       memcmp(fn+0x141,"\xc2\x0c\x00",3) ||
       memcmp(base+0x484429,"\xe8\xa2\xf7\xff\xff\x5d\x84\xdb",8))return -1;
    mixKey^=GetTickCount();
    return MH_CreateHook(fn,onConvert,(LPVOID*)&originalConvert)==MH_OK?1:-2;
}
