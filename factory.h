#pragma once
// Visual profile only. No link to the retired speaker / reception effects.
enum { ECONOMY, STANDARD, LUXURY };
static volatile LONG stereoTier=STANDARD,stereoModel,dialTime=-1;
static int clockLayout;
static int factoryTier(DWORD model){
    static const char *low[]={"airtug","benson","biff","blista","bobcat","boxville","burrito","burrito2",
        "bus","cabby","caddy","emperor","emperor2","esperanto","flatbed","forklift","futo","gburrito",
        "ingot","manana","marbella","moonbeam","mrtasty","mule","packer","packer2","pbus","perennial",
        "phantom","pony","primo","rancher","regina","rhapsody","ripley","rom","sabre2","solair","steed",
        "taxi","taxi2","towtruck","trash","vigero2","willard","yankee","yankee2"};
    static const char *high[]={"banshee","bullet","cavalcade","cavalcade2","cognoscenti","comet","coquette",
        "f620","feltzer","huntley","infernus","limo2","oracle","pmp600","pres","rebla","schafter","schafter2",
        "schafter3","serrano","serrano2","stretch","superd","superd2","supergt","turismo","washington"};
    for(unsigned i=0;i<sizeof(high)/sizeof(*high);i++)if(model==modelKey(high[i]))return LUXURY;
    for(unsigned i=0;i<sizeof(low)/sizeof(*low);i++)if(model==modelKey(low[i]))return ECONOMY;
    return STANDARD;
}
// Check both source pairs used by CE's GET_TIME_OF_DAY before reading them.
// The forced values take priority individually during scripted time changes.
static int checkDialLayout(void){
    const BYTE *q=GAME(0xbd7440);
    return q[0]==0x83 && q[1]==0x3d && q[6]==0xff && q[52]==0xc3 &&
        wordAt(q+2)==(DWORD)(uintptr_t)GAME(0x1295854) &&
        wordAt(q+9)==(DWORD)(uintptr_t)GAME(0x1295848) &&
        wordAt(q+16)==(DWORD)(uintptr_t)GAME(0x1295854) &&
        wordAt(q+28)==(DWORD)(uintptr_t)GAME(0x1295858) &&
        wordAt(q+35)==(DWORD)(uintptr_t)GAME(0x129584c) &&
        wordAt(q+46)==(DWORD)(uintptr_t)GAME(0x1295858);
}
static int dialMinutes(const int data[5]){
    int h=data[3]==-1?data[0]:data[3],m=data[4]==-1?data[1]:data[4];
    return (unsigned)h<24 && (unsigned)m<60?h*60+m:-1;
}
static void sampleFactory(DWORD now){
    static DWORD stamp;
    if(stamp && now-stamp<150)return;
    stamp=now;
    DWORD car=playerRadioCar(imageBase),key=0;
    WORD model;
    if(car && readRadio(car+0x2e,&model,2) && model<32768){
        DWORD info=locationWord((uintptr_t)GAME(0x1295cd8)+4*model);
        if(info)key=locationWord(info+0x3c);
    }
    if(key!=(DWORD)stereoModel){
        stereoModel=(LONG)key;
        stereoTier=factoryTier(key);
        if(stereoTier==LUXURY && !clockLayout)stereoTier=STANDARD;
    }
    int t[5];
    dialTime=stereoTier==LUXURY && clockLayout && readRadio((uintptr_t)GAME(0x1295848),t,sizeof t)?dialMinutes(t):-1;
}
