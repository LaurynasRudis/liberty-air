#pragma once
static float checkTone(int mode,float freq,float amp){
    Receiver r={0};double sum=0;
    for(int k=0;k<HZ;k++){
        float x=amp*sinf(k*(6.2831853f*freq/HZ));
        Pair y=receive(&r,(Pair){x,x},mode);
        assert(y.l==y.r && fabsf(y.l)<=1);
        if(k>HZ/2)sum+=y.l*y.l;
    }
    return sqrt(sum/(HZ/2));
}
static void checkReceiver(void){
    fmAmount=.9f;damageAmount=.7f;speakerAmount=1.f;rfAmount=1.f;
    assert(damageLevel(800)==0 && damageLevel(450)==0 && damageLevel(225)==50 && damageLevel(-100)==100);
    assert(reception((Place){30,1150,5},0,0)==95 && reception((Place){30,1150,25},0,0)==0);
    assert(reception((Place){0,0,8},6,0)==43 && reception((Place){0,0,-12},0,0)==48);
    assert(!settledCover(43) && !settledCover(0));
    for(int j=0;j<4;j++)settledCover(95);
    assert(settledCover(95)==95 && settledCover(0)==95 && settledCover(0)==0);
    float a=checkTone(0,65,.2f),b=checkTone(200,65,.2f);
    assert(a<b*.8f);
    float c=checkTone(100,11000,.2f),d=checkTone(packConditions(100,95,0),11000,.2f);
    assert(d<c*.8f);
    assert(checkTone(100,1000,.94f)<checkTone(100,1000,.2f)*4.3f);
    Receiver test={0};
    for(int j=0;j<128000;j++){
        Pair y=receive(&test,(Pair){1,-1},packConditions(j%201,100,100));
        assert(isfinite(y.l) && isfinite(y.r) && fabsf(y.l)<1 && fabsf(y.r)<1);
    }
    assert(checkTone(packConditions(0,100,100),0,0)==0);
    cacheEpoch=epoch-1;
    for(int k=0;k<1024;k++)ring[k]=(Frame){15000,-7000};
    conditions=100;receiverBlock(0,512,100);float x=recent[256].l;
    assert(tailFrame==512 && x!=recent[256].r);
    receiverBlock(0,512,100);assert(tailFrame==512 && recent[256].l==x);
    receiverBlock(256,512,100);assert(tailFrame==768 && recent[256].l==x);
    printf("PASS FM compression, silence, damage, cover hysteresis, stereo cache. Bass RMS budget/luxury %.3f/%.3f, treble street/garage %.3f/%.3f\n",a,b,c,d);
}
static double tone(double pitch,double t){return sin(6.28318530718*440*pow(2,(pitch-69)/12)*t);}
static Pair pattern(int k){
    static const int chords[][4]={{50,57,60,65},{48,55,59,64},{46,53,57,62},{45,52,55,61}};
    static const int hook[]={69,0,72,76,0,74,0,72,69,0,65,69,67,0,64,0};
    int beat=k/HZ,step=(k*4)/HZ;
    double t=k/(double)HZ,b=t-beat,s=t-step*.25,h=fmod(t,.125);
    double bass=.27*tone(chords[beat][0]-12+(b>.74?12:0),b)*exp(-1.7*fmod(b,.25))*fmin(1,180*fmod(b,.25));
    double kick=.44*sin(6.283185*(47*b+2.9*(1-exp(-b*40))))*exp(-16*b);
    unsigned seed=k*2654435761u;seed^=seed>>15;seed*=2246822519u;
    double noise=(int32_t)seed/2147483648.;
    double drums=kick+noise*(.077*exp(-105*h)+(b>=.5?.24*exp(-30*(b-.5)):0));
    double l=0,r=0;
    for(int j=0;j<4;j++){
        double e=.077*exp(-2.3*b)*fmin(1,b*200);
        l+=e*tone(chords[beat][j],b);r+=e*tone(chords[beat][j]+.08,b);
    }
    double lead=hook[step]?(.15*tone(hook[step],s)+.038*tone(hook[step]+12,s))*exp(-10*s)*fmin(1,500*s):0;
    float env=fmin(1,fmin(t*100,(4-t)*18));
    return (Pair){(bass+drums+l+lead)*env,(bass+drums+r+lead*.8)*env};
}
static int renderDemo(void){
    checkReceiver();
    static Pair music[4*HZ];
    for(int i=0;i<4*HZ;i++)music[i]=pattern(i);
    FILE *f=fopen("receiver.pcm","wb");assert(f);
    int modes[]={-1,100,0,200,packConditions(100,48,0),packConditions(100,95,0),packConditions(100,0,100)};
    for(unsigned m=0;m<7;m++){
        Receiver r={0};
        for(int k=0;k<4*HZ;k++){
            Pair y=modes[m]<0?music[k]:receive(&r,music[k],modes[m]);
            assert(fabsf(y.l)<=1 && fabsf(y.r)<=1);
            Frame z={(short)(y.l*30000),(short)(y.r*30000)};
            assert(fwrite(&z,sizeof z,1,f)==1);
        }
    }
    fclose(f);return 0;
}
