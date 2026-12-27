#pragma once
static int readRadio(uintptr_t,void*,unsigned);
static DWORD locationWord(uintptr_t p){
    DWORD n=0;return readRadio(p,&n,4)?n:0;
}
static struct {DWORD model;int grade;} fleet[640];
static int fleetCount;
static DWORD modelKey(const char *s){
    DWORD v=0;
    for(;*s;s++){
        unsigned char c=*s;if(c>='A' && c<='Z')c+=32;
        v+=c;v+=v<<10;v^=v>>6;
    }
    v+=v<<3;v^=v>>11;return v+(v<<15);
}
static int gradeFor(DWORD model){
    for(int k=fleetCount-1;k>=0;k--)if(fleet[k].model==model)return fleet[k].grade;
    return 100;
}
static void readGrades(const wchar_t *root,const wchar_t *relative){
    wchar_t file[MAX_PATH];
    if(wcslen(root)+wcslen(relative)>=MAX_PATH)return;
    wcscpy(file,root);wcscat(file,relative);
    FILE *f=_wfopen(file,L"r");if(!f)return;
    char row[1024];
    while(fleetCount<640 && fgets(row,sizeof row,f)){
        char name[64],type[32];int rating;
        if(sscanf(row," %63[^, ],%*[^,], %31[^, \t],",name,type)!=2)continue;
        if(_stricmp(type,"car") || name[0]=='#')continue;
        char *col=row;
        for(int i=0;i<12 && col;i++){col=strchr(col,',');if(col)++col;}
        if(!col || sscanf(col," %d",&rating)!=1 || rating<0 || rating>5)continue;
        static const int grades[]={0,0,45,100,160,200};
        fleet[fleetCount].model=modelKey(name);
        fleet[fleetCount++].grade=grades[rating];
    }
    fclose(f);
}
static float percentage(const wchar_t *ini,const wchar_t *key,int fallback){
    int n=GetPrivateProfileIntW(L"Receiver",key,fallback,ini);
    return n>=0 && n<=100?n*.01f:fallback*.01f;
}
static inline void setupReceiver(const wchar_t *ini){
    fmAmount=percentage(ini,L"Broadcast",90);
    damageAmount=percentage(ini,L"Damage",70);
    rfAmount=percentage(ini,L"Reception",100);
    speakerAmount=percentage(ini,L"Speakers",100);
    authentic=GetPrivateProfileIntW(L"Receiver",L"Enabled",0,ini)==1 &&
        (fmAmount || damageAmount || rfAmount || speakerAmount);
    probeRoof=rfAmount>0 && GetPrivateProfileIntW(L"Receiver",L"CheckCover",1,ini)==1;
    conditions=100;
    wchar_t path[MAX_PATH];
    DWORD n=GetModuleFileNameW(NULL,path,MAX_PATH);
    if(!authentic || !n || n>=MAX_PATH)return;
    wchar_t *slash=wcsrchr(path,L'\\');if(!slash)return;
    slash[1]=0;
    readGrades(path,L"common\\data\\vehicles.ide");
    readGrades(path,L"TLAD\\common\\data\\vehicles.ide");
    readGrades(path,L"TBoGT\\common\\data\\vehicles.ide");
    readGrades(path,L"update\\common\\data\\vehicles.ide");
}
typedef struct {float x,y,z;} Place;
static int damageLevel(float hp){
    return hp>=-4000 && hp<450 ? (int)(100*clampUnit((450-hp)/450.f)) : 0;
}
static int reception(Place v,float overhead,int interior){
    // Bounds from the MH8_carpark and MH3carpark map volumes. Prefer these
    // over a generic covered road when the roof is shared with the street.
    if((v.x>=14.54f && v.x<=126.19f && v.y>=1111.06f && v.y<=1168.65f && v.z>=0 && v.z<=9.46f) ||
       (v.x>=-762.92f && v.x<=-581.36f && v.y>=450 && v.y<=493.06f && v.z>=0 && v.z<=20.02f))
        return 95;
    if(v.z< -1.5f)return 48;
    if(overhead>=1.55f && overhead<=18){
        if(interior || overhead<3.6f)return 90;
        return 43;
    }
    return interior?65:0;
}
static int settledCover(int target){
    static int held,candidate,count;
    if(target==held){count=0;candidate=target;}
    else if(candidate!=target){candidate=target;count=1;}
    else if(++count>=(target?4:2)){held=candidate;count=0;}
    return held;
}
// Called from the native HUD pass. Never run game queries in an audio callback.
static DWORD playerRadioCar(BYTE *base){
    uintptr_t b=(uintptr_t)base-0x400000;
    DWORD id=locationWord(b+0x1036f14);
    DWORD info=id<32?locationWord(b+0x11a8808+4*id):0;
    DWORD ped=info?locationWord(info+0x598):0;
    DWORD car=ped && (locationWord(ped+0x26c)&4)?locationWord(ped+0xb30):0;
    DWORD pool=locationWord(b+0x12e22a4),h[4];BYTE tag;
    if(!car || !pool || !readRadio(pool,h,sizeof h) || !h[0] || !h[1] ||
       h[3]<0x1100 || h[3]>0x10000 || car<h[0] || (car-h[0])%h[3] ||
       (car-h[0])/h[3]>=h[2] || !readRadio(h[1]+(car-h[0])/h[3],&tag,1) || (tag&128)){
        return 0;
    }
    return car;
}
static void sampleVehicle(BYTE *base){
    static DWORD stamp;
    DWORD now=GetTickCount();if(now-stamp<200)return;stamp=now;
    uintptr_t b=(uintptr_t)base-0x400000;
    DWORD car=playerRadioCar(base);
    if(!car){conditions=100;settledCover(0);return;}
    WORD model=0;float hp=1000;
    readRadio(car+0x2e,&model,2);
    DWORD record=model<32768?locationWord(b+0x1295cd8+4*model):0;
    int quality=record?gradeFor(locationWord(record+0x3c)):100;
    DWORD damage=locationWord(car+0x10d0);
    if(damage)readRadio(damage+0x10ac,&hp,4);
    DWORD matrix=locationWord(car+0x20);
    Place v;int weak=0;
    if(matrix && readRadio(matrix+0x30,&v,sizeof v) &&
       fabsf(v.x)<5000 && fabsf(v.y)<5000 && fabsf(v.z)<1000){
        int inside=locationWord(car+0xb0)!=0 && locationWord(car+0xb8)!=0;
        float z=0,roof=0;
        typedef BYTE (__cdecl *Ground)(float,float,float,float*);
        Ground ground=(Ground)(b+0xb962d0);
        if(probeRoof && !memcmp((void*)ground,"\x51\xf3\x0f\x10\x44\x24\x10\x6a\x04\x6a\x00",11)
           && ground(v.x,v.y,v.z+18.f,&z))roof=z-v.z;
        weak=reception(v,roof,inside);
    }
    InterlockedExchange(&conditions,packConditions(quality,settledCover(weak),damageLevel(hp)));
}
