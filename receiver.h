#pragma once
// DSP is invoked only on marked music voices, before the game's spatial effects.
// One frame index drives both planes so neither the compressor nor the simulated
// reception can make the stereo image wobble.
typedef struct {float l,r;} Pair;
typedef struct {float dc,bass,body,high,roof,box,cone,sub;} Tone;
typedef struct {
    Tone channel[2];
    float env,quality,weak,damage,noise,flutter,drift,signal;
    unsigned random,phase;
} Receiver;
static float fmAmount,speakerAmount,damageAmount,rfAmount;
static int authentic,probeRoof;
static volatile LONG conditions;
static float clampUnit(float x){return x<0?0:x>1?1:x;}
static LONG packConditions(int grade,int cover,int damage){
    return (grade&255)|((cover&255)<<8)|((damage&255)<<16);
}
static float nextNoise(Receiver *d){
    unsigned x=d->random;
    if(!x)x=0x29fcdaf3;
    x^=x<<13;x^=x>>17;x^=x<<5;d->random=x;
    return (float)(int32_t)x*(1.f/2147483648.f);
}
static float tint(Tone *t,float x,float q,float weak,float broken,float gain,float hiss){
    // DC rejection, low shelf, presence and band-limited FM top end.
    t->dc+=.0042f*(x-t->dc);x-=t->dc;
    t->bass+=.019f*(x-t->bass);
    t->body+=.207f*(x-t->body);
    t->high+=.795f*(x-t->high);
    float cheap=q<0?-q:0;
    float clear=q>0?q:0;
    // A broadcast presence lift with rolled-off extremes. Use a separate
    // low-mid shelf for small speakers and a deeper shelf for premium systems.
    t->box+=.053f*(x-t->box);
    t->sub+=.012f*(x-t->sub);
    float fm=.94f*t->high+.50f*(t->body-t->box)-.33f*t->bass;
    float y=x+fmAmount*(fm-x);
    float small=2.65f*(t->body-t->box)+.29f*(t->high-t->body);
    y+=cheap*(small-y);
    y+=clear*(.92f*t->sub+.30f*(x-t->body)-.18f*(t->body-t->box));
    y*=gain;
    // Two smooth low-pass stages simulate progressively weaker reception.
    float muffled=clampUnit(weak*1.52f+.53f*cheap+.23f*broken);
    float a=.83f-.74f*muffled;
    t->roof+=a*(y-t->roof);
    t->cone+=a*(t->roof-t->cone);
    y+=muffled*(t->cone-y);
    float driven=y*(1.f+5.f*broken);
    float clipped=driven/(1.f+fabsf(driven)*1.6f);
    y+=.72f*broken*(clipped-y);
    y+=hiss;
    if(fabsf(y)>.91f){
        float v=fabsf(y)-.91f;
        y=copysignf(.91f+.089f*v/(v+.089f),y);
    }
    return y;
}
static Pair receive(Receiver *d,Pair in,LONG scene){
    float q=((scene&255)-100)*.01f*speakerAmount;
    float r=((scene>>8)&255)*.01f*rfAmount;
    float dmg=((scene>>16)&255)*.01f*damageAmount;
    d->quality+=.00018f*(q-d->quality);
    d->weak+=.00025f*(r-d->weak);
    d->damage+=.00015f*(dmg-d->damage);
    float strength=d->weak,broken=d->damage;
    float peak=fmaxf(fabsf(in.l),fabsf(in.r));
    d->env+=(peak>d->env?.004f:.00013f)*(peak-d->env);
    float reduction=clampUnit((d->env-.16f)*1.35f);
    float gain=1.f+fmAmount*(.32f-1.08f*reduction);
    if(!(d->phase++%3500))d->drift=nextNoise(d);
    d->flutter+=.0012f*(d->drift-d->flutter);
    float fade=.5f+.5f*d->flutter;
    float burst=clampUnit((fade-.59f)*4.4f);
    float loss=clampUnit(strength*(.22f+.93f*burst));
    gain*=(1.f-.90f*loss)*(1.f-broken*.13f*fade);
    float n=nextNoise(d);d->noise+=.27f*(n-d->noise);
    float active=clampUnit(d->env*45.f);
    d->signal+=.001f*(active-d->signal);
    float hiss=(n-d->noise)*d->signal*(strength*(.019f+.059f*burst)+.0045f*broken);
    float mid=.5f*(in.l+in.r);
    float narrow=clampUnit(strength*.95f+(q<0?-q*.80f:0));
    in.l+=narrow*(mid-in.l);in.r+=narrow*(mid-in.r);
    return (Pair){tint(&d->channel[0],in.l,d->quality,strength,broken,gain,hiss),
                  tint(&d->channel[1],in.r,d->quality,strength,broken,gain,hiss)};
}
#define RECENT 16384u
static Receiver dsp;
static Pair recent[RECENT];
static unsigned tailFrame,history,cacheEpoch;
static void receiverBlock(unsigned pos,unsigned count,int gain){
    unsigned back=tailFrame-pos;
    if(cacheEpoch!=(unsigned)epoch || back>history){
        dsp=(Receiver){0};history=0;tailFrame=pos;back=0;cacheEpoch=(unsigned)epoch;
    }
    LONG state=conditions;
    for(unsigned i=back;i<count;i++){
        unsigned j=tailFrame++;
        Frame x=ring[j&(RING-1)];
        Pair y={boosted(x.l,gain)*(1.f/32767.f),boosted(x.r,gain)*(1.f/32767.f)};
        recent[j&(RECENT-1)]=receive(&dsp,y,state);
        if(history<RECENT)history++;
    }
}

