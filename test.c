#define TEST_APP
#include "native.c"
#undef NDEBUG
#include <assert.h>
#include "receiver_test.h"
#include <mmsystem.h>
static int reports;
static void __cdecl fakeAsk(ScriptCall *c){*c->result=35;}
static void __cdecl fakeLabel(ScriptCall *c){*c->result=0;}
static void __cdecl fakeReport(ScriptCall *c){reports++;}
static void checkVehicleSwitch(void){
    // Exercise the same validated pool and model lookups as the HUD on a mock game image.
    BYTE *previous=imageBase;imageBase=calloc(1,0x1000000);assert(imageBase);
    BYTE *info=imageBase+0x1000,*ped=imageBase+0x2000,*car=imageBase+0x3000,*record=imageBase+0x6000;
    BYTE tag=0;
    DWORD pool[]={(DWORD)(uintptr_t)car,(DWORD)(uintptr_t)&tag,1,0x2000};
    *(DWORD*)GAME(0x11a8808)=(DWORD)(uintptr_t)info;
    *(DWORD*)(info+0x598)=(DWORD)(uintptr_t)ped;
    *(DWORD*)(ped+0x26c)=4;
    *(DWORD*)(ped+0xb30)=(DWORD)(uintptr_t)car;
    *(DWORD*)GAME(0x12e22a4)=(DWORD)(uintptr_t)pool;
    *(WORD*)(car+0x2e)=7;
    *(DWORD*)(GAME(0x1295cd8)+28)=(DWORD)(uintptr_t)record;
    BYTE *code=GAME(0xbd7440);
    int idx[]={2,9,16,28,35,46},rel[]={12,0,12,16,4,16};
    code[0]=0x83;code[1]=0x3d;code[6]=0xff;code[52]=0xc3;
    assert(!checkDialLayout());
    for(int i=0;i<6;i++){
        DWORD ptr=(DWORD)(uintptr_t)(GAME(0x1295848)+rel[i]);
        memcpy(code+idx[i],&ptr,4);
    }
    clockLayout=checkDialLayout();assert(clockLayout);
    int *clock=(int*)GAME(0x1295848);clock[0]=22;clock[1]=10;clock[3]=clock[4]=-1;
    *(DWORD*)(record+0x3c)=modelKey("blista");sampleFactory(1000);
    assert(stereoTier==ECONOMY && dialTime==-1);
    *(DWORD*)(record+0x3c)=modelKey("sultan");sampleFactory(1200);
    assert(stereoTier==STANDARD && dialTime==-1);
    *(DWORD*)(record+0x3c)=modelKey("cognoscenti");sampleFactory(1400);
    assert(stereoTier==LUXURY && dialTime==1330);
    clock[3]=6;clock[4]=13;sampleFactory(1600);assert(dialTime==373);
    tag=128;sampleFactory(1800);assert(stereoTier==STANDARD && dialTime==-1);
    free(imageBase);imageBase=previous;clockLayout=0;
    puts("PASS simulated vehicle switches, inactive pool entry and time overrides");
}
static void checkDisplay(void){
    checkVehicleSwitch();
    wchar_t out[25];
    DWORD d=rdsWindow(out,L"abcdefghijklmnopqrstuvwxyz",L"",0);
    assert(d>=6500 && !wcscmp(out,L"ABCDEFGHIJKLMNOPQRSTUVWX"));
    rdsWindow(out,L"abcdefghijklmnopqrstuvwxyz",L"",215);
    assert(!wcscmp(out,L"BCDEFGHIJKLMNOPQRSTUVWXY"));
    rdsWindow(out,L"abcdefghijklmnopqrstuvwxyz",L"",25*215);
    assert(!wcsncmp(out,L"Z * ABC",7));
    rdsMode=2;rdsWindow(out,L"abcdefghijklmnopqrstuvwxyz",L"",29*215);
    assert(out[0]=='A');
    assert(rdsWindow(out,L"song~%",L"band",0)==6500 && !wcsncmp(out,L"BAND - SONG  ",13));
    float off;
    screenMs=6500;
    assert(screenScroll(2150,420,&off,0)==255 && off==0);
    assert(screenScroll(2150+215,420,&off,0)==255 && off==42);
    assert(screenScroll(3600000,420,&off,0)==255 && off>=0 && off<420);
    assert(screenScroll(1600,420,&off,1)==0);
    rdsMode=1;assert(screenScroll(6500,420,&off,0)==0 && screenScroll(6300,420,&off,0)==127);
    assert(screenScroll(7100,2500,&off,0)==255);
    assert(factoryTier(modelKey("blista"))==ECONOMY && factoryTier(modelKey("SULTAN"))==STANDARD);
    assert(factoryTier(modelKey("cognoscenti"))==LUXURY && factoryTier(modelKey("schafter"))==LUXURY);
    assert(factoryTier(modelKey("oracle"))==LUXURY && factoryTier(0)==STANDARD);
    int gt[]={23,59,0,-1,-1};
    assert(dialMinutes(gt)==1439);gt[3]=0;gt[4]=0;assert(dialMinutes(gt)==0);
    gt[3]=-1;assert(dialMinutes(gt)==1380);gt[4]=60;assert(dialMinutes(gt)<0);
    puts("PASS factory tiers, game clock overrides, continuous wrap, long and short titles, fade and always-on");
    wchar_t dir[MAX_PATH];assert(GetTempPathW(MAX_PATH,dir) && GetTempFileNameW(dir,L"LAR",0,tagFile));
    tagKeys[0]=modelKey("TM_82_9000");
    askTrack=fakeAsk;hasLabel=fakeLabel;reportTrack=fakeReport;zitReady=1;
    source=1;mixHook=1;mixAt=mixLAt=mixRAt=GetTickCount();mixLeft=mixRight=1;
    timing->metadata=2;timing->updated=GetTickCount();timing->state=1;timing->showTitle=1;timing->blocked=0;mixHold=0;
    wcscpy(timing->artist,L"Artist");wcscpy(timing->title,L"Song");
    DWORD ret=0,arg=(DWORD)(uintptr_t)"TM_82_9000";ScriptCall sc={&ret,1,&arg};
    querySong(&sc);assert(ret==9000 && !tagCount);
    ret=0;checkSongLabel(&sc);assert(ret==1);
    arg=9000;sendSong(&sc);assert(tagCount==1 && !reports && !tagFailures);
    querySong(&sc);sendSong(&sc);assert(tagCount==1);
    wcscpy(timing->title,L"Other");
    assert(!wcscmp(tagText(tagKeys[0]),L"ZiT! Spotted Artist: Song"));
    timing->showTitle=0;querySong(&sc);assert(ret==35);
    arg=35;sendSong(&sc);assert(reports==1);
    assert(DeleteFileW(tagFile));
    puts("PASS RDS scrolling, wrap, filtering, ZiT lookup, deduplication and fallback");
}
static volatile int visits;
__attribute__((noinline)) static void __thiscall fakeConvert(void *voice,float *dst,const short *pcm,unsigned n){
    if(voice)for(unsigned i=0;i<n;i++)dst[i]=pcm[i]*(1.f/32767.f);
}
static ConvertFn volatile convert=fakeConvert;
__attribute__((noinline)) static unsigned char __thiscall fakeOpen(void *reader,const wchar_t *path,unsigned arg,int scan){
    visits++;return reader && path && arg==42 && (scan==1 || scan==0);
}
__attribute__((noinline)) static unsigned char __thiscall fakeDecode(void *reader,short *a,short *b,unsigned bytes){
    visits++;if(!reader)return 0;
    memset(a,0,bytes);if(b)memset(b,0,bytes);return 1;
}
static short a[4098],b[4098];
static OpenFn volatile openReader=fakeOpen;
static DecodeFn volatile decode=fakeDecode;
static int peak(short *v,int n){int m=0;for(int j=0;j<n;j++)if(abs(v[j])>m)m=abs(v[j]);return m;}
static int testLoop(void){
    // Isolated input. Only this test process and a short quiet test chord.
    static ClockData feedback;timing=&feedback;
    static Frame audio[44100];
    for(int k=0;k<44100;k++){
        double t=k/44100.,env=sin(3.14159265*t);
        audio[k].l=audio[k].r=(short)(170*env*(sin(1382.30*t)+sin(2073.45*t)));
    }
    HWAVEOUT w; WAVEHDR buf={.lpData=(char*)audio,.dwBufferLength=sizeof audio};
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
    Input i={0};HRESULT hr=startInput(&i,GetCurrentProcessId());
    if(FAILED(hr)){printf("Loopback failed %08lx\n",(long)hr);return 1;}
    UINT id=0;
    for(;id<waveOutGetNumDevs();id++){
        WAVEOUTCAPSW caps={0};
        if(!waveOutGetDevCapsW(id,&caps,sizeof caps)&&!wcsncmp(caps.szPname,L"CABLE Input (VB-Audio",21))break;
    }
    if(id==waveOutGetNumDevs())return 3;
    printf("Testing VB-CABLE wave device %u\n",id);
    if(waveOutOpen(&w,id,&fmt,0,0,CALLBACK_NULL))return 2;
    waveOutPrepareHeader(w,&buf,sizeof buf);
    waveOutWrite(w,&buf,sizeof buf);
    int ok=0,max=0; DWORD since=GetTickCount();head=0;cursor=0;prebuffer=1;source=1;
    unsigned next=0;
    while(GetTickCount()-since<1350){
        Sleep(5);assert(SUCCEEDED(pump(&i,&ok)));
        if((unsigned)head>=next+4410){
            next+=4410;
            fill(a,NULL,4096);int p=peak(a,2048);if(p>max)max=p;
        }
    }
    assert(feedback.audioAt && (DWORD)feedback.audioAt-since>180);
    puts("PASS repeated non-silent PCM timestamps");
    waveOutReset(w);waveOutUnprepareHeader(w,&buf,sizeof buf);waveOutClose(w);
    stopInput(&i);
    // One-second chord, left channel contains 220 and 330 Hz.
    for(int freq=220;freq<=330;freq+=110){
        double best=-1;int match=0;
        for(int f=freq-5;f<=freq+5;f++){
            double re=0,im=0;
            for(int k=0;k<head;k++){
                double angle=6.28318530718*k*f/HZ;
                re+=ring[k].l*cos(angle);im+=ring[k].l*sin(angle);
            }
            if(re*re+im*im>best){best=re*re+im*im;match=f;}
        }
        printf("VB-CABLE tone %d Hz -> %d Hz\n",freq,match);
        assert(match==freq);
    }
    printf("Isolated process -> ring -> native stereo planes: %ld frames, peak %d\n",head,max);return !ok || max<30;
}
#include "screen_test.h"
#include "menu_test.h"
int main(int argc,char **argv){
    // The test-only player signals the parent without opening any audio devices.
    wchar_t eventName[96];
    if(argc==1 && GetEnvironmentVariableW(L"LA_TEST_PLAYER_EVENT",eventName,96)){
        HANDLE event=OpenEventW(EVENT_MODIFY_STATE,FALSE,eventName);
        if(!event)return 7;
        SetEvent(event);CloseHandle(event);return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--picker-result")){
        wchar_t ini[MAX_PATH];
        assert(GetFullPathNameW(L"LibertyAir2.ini",MAX_PATH,ini,NULL)>0);
        initPlayerMenu(0);assert(playerCount()==6);
        pickerState=PICK_OPEN;
        assert(!pickerDone(1) && pickerState==PICK_IDLE && !chosenPlayer && !menuFailures);
        pickerState=PICK_OPEN;
        assert(!pickerDone(2) && !chosenPlayer && menuFailures==1);
        assert(pickerDone(0) && pickerState==PICK_SWITCH);
        adoptPickedPlayer(ini);
        assert(chosenPlayer==CUSTOM_PLAYER && openCustom==1 && pickerState==PICK_IDLE);
        assert(playerCount()==7 && nextPlayer(0,-1)==CUSTOM_PLAYER);
        assert(!wcscmp(radioSetting(LA_APP),L"My Player"));
        assert(!wcscmp(radioSetting(LA_OPEN),L"Auto"));
        activePlayer=CUSTOM_PLAYER;
        // Mimic the helper replacing the INI while the ASI is already loaded.
        wchar_t replacement[MAX_PATH];
        assert(GetFullPathNameW(L"Second.ini",MAX_PATH,replacement,NULL)>0);
        assert(ReplaceFileW(ini,replacement,NULL,0,NULL,NULL));
        assert(pickerDone(0) && pickerState==PICK_SWITCH);
        adoptPickedPlayer(ini);
        assert(chosenPlayer==activePlayer && !openCustom && pickerState==PICK_IDLE);
        assert(!wcscmp(radioSetting(LA_APP),L"Second Player"));
        assert(!wcscmp(radioSetting(LA_OPEN),L"Manual"));
        puts("PASS live picker, cancellation, failure, same-ID replacement and preference reload");
        return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--custom-player")){
        assert(loadCustomPlayer(L".\\LibertyAir2.ini"));
        activePlayer=CUSTOM_PLAYER;
        assert(playerProcess(GetCurrentProcessId()));
        assert(selectedProcess()==GetCurrentProcessId());
        swprintf(eventName,96,L"Local\\LibertyAirFixture_%lu",GetCurrentProcessId());
        HANDLE event=CreateEventW(NULL,TRUE,FALSE,eventName);assert(event);
        assert(SetEnvironmentVariableW(L"LA_TEST_PLAYER_EVENT",eventName));
        assert(openSelectedPlayer() && WaitForSingleObject(event,4000)==WAIT_OBJECT_0);
        SetEnvironmentVariableW(L"LA_TEST_PLAYER_EVENT",NULL);CloseHandle(event);
        puts("PASS launching the exact test player with a spaced path and no extra arguments");
        customFile[3]=customFile[3]==L'X'?L'Y':L'X';
        assert(!playerProcess(GetCurrentProcessId()));
        assert(loadCustomPlayer(L".\\LibertyAir2.ini"));
        return testMenus(0);
    }
    if(argc==2 && !strcmp(argv[1],"--menus"))return testMenus(0);
    if(argc==2 && !strcmp(argv[1],"--stock-menus"))return testMenus(2);
    if(argc==2 && !strcmp(argv[1],"--stock-verify")){
        BYTE fill[40],scroll[40];FILE *f=fopen("stock-probe.bin","rb");assert(f);
        assert(fread(fill,1,40,f)==40 && fread(scroll,1,40,f)==40);fclose(f);
        assert(menuImplementation(fill,scroll,NULL,0x400000)==1);
        assert(wordAt(fill+10)==0x1160c40 && wordAt(scroll+25)==0x19d33a4);
        BYTE other[40]={0xe9};
        DWORD jump=(DWORD)(uintptr_t)mockFill-(DWORD)(uintptr_t)(other+5);
        memcpy(other+1,&jump,4);
        assert(menuImplementation(other,scroll,NULL,0x400000)==3);
        assert(menuImplementation(fill,other,NULL,0x400000)==3);
        fill[0]^=1;assert(menuImplementation(fill,scroll,NULL,0x400000)==0);
        fill[0]^=1;scroll[18]^=1;assert(menuImplementation(fill,scroll,NULL,0x400000)==0);
        puts("PASS original and mixed third-party menu handlers, incompatible signatures rejected");
        return testMenus(3);
    }
    if(argc==2 && !strcmp(argv[1],"--local-menus"))return testMenus(1);
    if(argc==3 && !strcmp(argv[1],"--screen"))return testScreen(argv[2]);
    if(argc==3 && !strcmp(argv[1],"--stations")){
        wchar_t root[MAX_PATH];assert(MultiByteToWideChar(CP_ACP,0,argv[2],-1,root,MAX_PATH));
        loadStations(root);
        printf("Loaded %d stations and %d captions\n",stationCount,captionCount);
        assert(stationCount==23 && captionCount>=394 && captions[32][0]);
        assert(stationByCode("INDEPENDENT")>=0 && stationByCode("BEAT_95")>=0 && stationByCode("UNKNOWN")==-1);
        puts("PASS installed game station labels, song captions and unknown station");
        return 0;
    }

    (void)worker;
    if(argc==2 && !strcmp(argv[1],"--receiver-demo"))return renderDemo();
    if(argc==3 && !strcmp(argv[1],"--fleet")){
        wchar_t root[MAX_PATH];assert(MultiByteToWideChar(CP_ACP,0,argv[2],-1,root,MAX_PATH));
        readGrades(root,L"\\common\\data\\vehicles.ide");
        printf("Loaded %d vehicles, Emperor %d, Cognoscenti %d\\n",fleetCount,gradeFor(modelKey("emperor")),gradeFor(modelKey("cognoscenti")));
        assert(fleetCount>80 && gradeFor(modelKey("emperor"))==0 && gradeFor(modelKey("cognoscenti"))==200);return 0;
    }
    CoInitializeEx(NULL,COINIT_MULTITHREADED);
    if(argc==2 && !strcmp(argv[1],"--live-test"))return testLoop();
    if(argc==2 && !strcmp(argv[1],"--router")){
        wchar_t file[MAX_PATH];GetModuleFileNameW(NULL,file,MAX_PATH);
        HANDLE router=runRouter(file);assert(router);
        assert(WaitForSingleObject(router,3000)==WAIT_TIMEOUT);
        puts("Router running. Exiting stand-in host.");return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--probe")){
        assert(SUCCEEDED(CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_ALL,&IID_IMMDeviceEnumerator,(void**)&devices)));
        int same=0;DWORD pid=findPlayer(&same);printf("Spotify default=%d separate=%d\n",same,pid!=0);return 0;
    }
    if(argc==2 && !strcmp(argv[1],"--clock")){
        wchar_t file[MAX_PATH];GetModuleFileNameW(NULL,file,MAX_PATH);
        assert(setupTiming(file));
        HANDLE h=launchHelper(file,L"LibertyAirClock.exe");assert(h);
        for(int k=0;k<50&&!timing->updated;k++)Sleep(100);
        assert(timing->updated && GetTickCount()-(DWORD)timing->updated<1200);
        printf("PASS read-only clock connection, status %ld\n",timing->state);
        assert(!timing->active && !timing->serial);
        wchar_t slot[MAX_PATH];assert(makeSlot(slot,24300));
        wprintf(L"%ls\n",slot);return 0;
    }
    assert(installRadio()==-1); // non-game image must be refused
    assert(MH_Initialize()==MH_OK);
    assert(MH_CreateHook(fakeOpen,onOpen,(LPVOID*)&originalOpen)==MH_OK);
    assert(MH_CreateHook(fakeDecode,onDecode,(LPVOID*)&originalDecode)==MH_OK);
    assert(MH_EnableHook(MH_ALL_HOOKS)==MH_OK);
    makeDemo();
    if(argc==2 && !strcmp(argv[1],"--preview")){
        FILE *f=fopen("loop.raw","wb");assert(f);
        assert(fwrite(riff,sizeof(short),LOOP,f)==LOOP);fclose(f);return 0;
    }
    int r1=1,r2=2;
    assert(openReader(&r1,L"C:\\Test\\Liberty Air 03.mp3",42,0));
    assert(openReader(&r2,L"Other.mp3",42,0));
    assert(opens==1);
    a[2048]=b[2048]=1729;
    assert(decode(&r1,a,b,4096));
    assert(peak(a,2048)>100 && peak(b,2048)>100 && a[2048]==1729 && b[2048]==1729);
    assert(!memcmp(a,a+1024,2048));
    assert(decode(&r2,a,NULL,4096) && !peak(a,2048));
    assert(openReader(&r1,L"Liberty Air 01.mp3",42,1));
    assert(decode(&r1,a,NULL,4096) && !peak(a,2048));
    assert(openReader(&r1,L"LIBERTY AIR 05.MP3",42,0));
    enum { bytes=507904, samples=bytes/2, frames=bytes/4 };
    static short bigA[samples+2], bigB[samples+2];
    bigA[samples]=bigB[samples]=13579;
    LONG before=delivered;
    for(int k=0;k<6;k++){
        assert(decode(&r1,bigA,k%2?bigB:NULL,bytes));
        assert(peak(bigA,frames)>100 && !memcmp(bigA,bigA+frames,frames*2));
        if(k%2)assert(peak(bigB,frames)>100 && !memcmp(bigB,bigB+frames,frames*2));
        assert(bigA[samples]==13579 && bigB[samples]==13579);
    }
    assert(delivered==before+6);
    puts("PASS: 507904-byte game requests, single and double buffers, demo wrap and bounds");
    source=2;assert(decode(&r1,a,NULL,4096) && !peak(a,2048));
    static Frame x[16384];for(int j=0;j<16384;j++)x[j]=(Frame){1234,-2345};
    assert(boosted(1000,liveLevel)==1600);
    for(int k=-32768;k<=32767;k++){
        assert(abs(boosted(k,400))<32500);
        if(k>-32768)assert(boosted(k,160)>=boosted(k-1,160));
    }
    puts("PASS: live gain and peak limiter");
    liveLevel=100;
    source=1;level=100;pushAudio(x,16384);
    assert(decode(&r1,a,b,4096));assert(a[0]==1234 && a[1024]==-2345 && b[0]==1234 && b[2047]==-2345);
    resetInput();source=1;
    assert(decode(&r1,a,NULL,4096) && !peak(a,2048)); // no replay on reconnect
    for(int k=0;k<80;k++)pushAudio(x,16384);
    assert(decode(&r1,a,NULL,4096) && a[0]==1234); // ring wrap
    for(int k=0;k<16;k++)pushAudio(x,16384);
    assert(decode(&r1,bigA,bigB,bytes));
    assert(bigA[0]==1234 && bigB[samples-1]==-2345 && bigB[samples]==13579);
    puts("PASS: live feed at GTA IV block size");
    // 2.1.1 session cadence, including the early read following a track change.
    static const unsigned gaps[]={2953,3000,2969,2968,2985,2234,2953,2985,2968,2954,2968,2985,2984,2219,2969,2968,2969,2984,2969,2969,2969,2250,2953,2984,2969,2984,2938,2984,2969,2219,2984,2984,2969,2969,2984,2969,2969,2234,2969,2984,2953,2985,2969,2953,2953};
    static Frame seq[480000];
    for(int k=0;k<480000;k++)seq[k]=(Frame){880,-990};
    for(int change=0;change<=1;change++){
        resetInput();source=1;opens++;pushAudio(seq,470000);
        LONG missed=misses,shortened=partial;
        assert(decode(&r1,bigA,change?bigB:NULL,bytes));
        unsigned pos=cursor;
        for(int k=0;k<=(int)(sizeof gaps/sizeof *gaps);k++){
            unsigned ms=k?gaps[k-1]:(change?1594:2984);
            pushAudio(seq,ms*HZ/1000);
            assert(decode(&r1,bigA,NULL,bytes));
            pos+=frames;
            assert(cursor==pos && bigA[0]==880 && bigA[samples-1]==-990);
        }
        assert(misses==missed && partial==shortened);
        printf("PASS early reads, initial buffers=%d, no gaps or repeats, reserve=%ld ms\n",change+1,reserveMs);
    }
    resetInput();source=1;pushAudio(seq,frames-100);
    assert(decode(&r1,bigA,NULL,bytes));
    unsigned prefix=100+HZ*165/100;
    assert(!bigA[prefix-1] && bigA[prefix]==880 && bigA[samples-1]==-990);
    assert(reserveMs==1650);
    for(int j=0;j<2;j++){
        static const unsigned burst[]={125,2219,2969,2984,2219,2984,2985,2968,2969,2969,2969};
        resetInput();source=1;opens++;
        pushAudio(seq,j?470000:frames-100);
        assert(decode(&r1,bigA,j?bigB:NULL,bytes));
        unsigned pos=cursor;
        LONG gapsBefore=partial,missed=misses;
        for(int k=j?0:1;k<11;k++){
            pushAudio(seq,burst[k]*HZ/1000);
            assert(decode(&r1,bigA,NULL,bytes));
            pos+=frames;
            assert(pos==cursor && bigA[0]==880 && bigA[samples-1]==-990);
        }
        assert(partial==gapsBefore && misses==missed);
        printf("PASS %s, no repeated or missing frames, reserve %ld ms\n",j?"125ms burst":"reconnect",reserveMs);
    }
    assert(!decode(NULL,a,b,4096));
    wchar_t file[MAX_PATH];GetModuleFileNameW(NULL,file,MAX_PATH);
    assert(setupTiming(file));
    assert(gameFlags(1,0,0,0,1,0)==0);
    assert(gameFlags(0,1,1,0,1,0)==(AWAY|MENU|PAUSE));
    assert(gameFlags(1,0,0,1,1,0)==CINEMA);
    assert(gameFlags(1,0,0,0,0,0)==LOADING && gameFlags(1,0,0,0,1,1250)==LOADING);
    assert(stableReason(AWAY|MENU,1000) && stableReason(MENU,1500));
    assert(stableReason(0,1800) && !stableReason(0,2000));
    puts("PASS focus, menu, map, cutscene, loading and overlapping pause conditions");
    publishTune(1000,1);publishTune(1550,1);assert(!timing->tunedAt);
    publishTune(1600,0);publishTune(1700,1);assert(!timing->tunedAt);
    publishTune(2450,1);assert(timing->tunedAt==2450);
    publishTune(2500,0);assert(!timing->tunedAt);
    puts("PASS station debounce and tune-out");
    timing->active=1;timing->len=180000;timing->pos=60000;timing->state=1;
    source=1;beginning=head-470000;DWORD deadline=0;timing->updated=123000;
    assert(slotLength(123000,&deadline)==130658 && deadline==243000);
    assert(!slotLength(124500,&deadline));
    timing->pos=179000;assert(!slotLength(123000,&deadline));
    timing->pos=60000;timing->updated=GetTickCount();
    assert(openReader(&r1,L"Liberty Air 02.mp3",42,0));
    assert(planMs>130500 && planMs<=130658 && timing->serial==opens);
    unsigned actual=planMs;
    wchar_t generated[MAX_PATH];swprintf(generated,MAX_PATH,L"%ls1.mp3",tempBase);
    assert(CopyFileW(generated,L"trial.mp3",FALSE));assert(DeleteFileW(generated));
    assert(openReader(&r2,L"Liberty Air 04.mp3",42,1) && timing->files==1);
    resetInput();source=1;pushAudio(seq,470000);
    limitFrames[0]=frames+150;
    assert(decode(&r1,bigA,bigB,bytes));
    assert(bigA[samples-1]==-990 && bigB[149]==880 && bigB[150]==880 && bigB[frames+150]==-990 && bigB[samples]==13579);
    unsigned position=cursor;
    unsigned delays[]={2953,2984,2969,6985,2969};
    for(int k=0;k<5;k++){
        pushAudio(seq,delays[k]*HZ/1000);
        previous=GetTickCount()-delays[k];
        assert(decode(&r1,bigA,NULL,bytes));
        position+=frames;
        assert(cursor==position && bigA[0]==880 && bigA[samples-1]==-990);
    }
    printf("PASS timed open %u ms, continuous samples past cue, late request and stale timing fallback\n",actual);
    static BYTE stream[0xbd0],channel[0xa0],decoder[0x200b8],vt[64];
    BYTE *handle=decoder;
    mp3Table=vt;*(BYTE**)decoder=vt;*(LONG*)(decoder+0x20028)=900000;
    *(BYTE**)(stream+0x98c)=channel;*(void**)(channel+0x94)=&handle;
    *(DWORD*)(channel+0x98)=1;
    stream[0xbc0]=2;stream[0xbcc]=1;stream[0xbc8]=3;
    LONG *len=(LONG*)(stream+0x994),*trim=(LONG*)(stream+0xbbc);
    *len=900000;*trim=19014;
    adjustStation(stream);assert(*len==900000 && *trim==19014);
    readers[0]=&handle;
    timing->serial=serials[0]=22;timing->updated=100000;
    predicted[0]=140000;duration[0]=128700;usedFrames[0]=80*HZ;
    timing->len=240000;timing->pos=1000;
    assert(retime(0,&handle,100000,8*HZ));adjustStation(stream);
    assert(*len==327650 && !*trim && timing->end==339000);
    assert(*(LONG*)(decoder+0x20028)==*len);
    timing->len=45000;timing->pos=2000;timing->updated=103000;usedFrames[0]+=3*HZ;
    assert(retime(0,&handle,103000,8*HZ));adjustStation(stream);
    assert(*len==134650 && timing->end==146000);
    timing->pos=30000;timing->updated=106000;usedFrames[0]+=3*HZ;
    assert(retime(0,&handle,106000,8*HZ));adjustStation(stream);
    assert(*len==109650 && timing->end==121000);
    lastRead[0]=119000;timing->len=230000;timing->pos=1100;timing->updated=122100;
    assert(!retime(0,&handle,122100,8*HZ) && finished[0] && timing->end==121000);
    assert(!retime(0,&handle,122100,8*HZ) && *len==109650);
    puts("PASS longer and shorter skips, seek, natural song change, native cue adjustment and unrelated stream guard");
    usedFrames[0]=limitFrames[0]+16*HZ;
    timing->serial=23;assert(!stalledSlot(0));timing->serial=22;
    assert(stalledSlot(0));
    assert(retime(0,&handle,122100,8*HZ) && !finished[0] && !stalledSlot(0));
    puts("PASS stale slot recovery and reader guard");
    static BYTE ad[0xbcd-0x990];DWORD one=1,ten=10000;
    memcpy(ad,&one,4);memcpy(ad+4,&ten,4);ad[0xbc8-0x990]=3;ad[0xbc0-0x990]=6;
    assert(spoken(ad));ad[0xbcc-0x990]=1;assert(!spoken(ad));
    framesLast=126976;
    assert(!breakPrimed(6000,6*HZ-1) && breakPrimed(6000,6*HZ));
    framesLast=253952;
    assert(!breakPrimed(6000,6*HZ) && breakPrimed(10500,11*HZ));
    timing->heartbeat=49000;timing->request=1;
    assert(holdingCapture(50000) && !holdingCapture(54000));
    timing->request=0;timing->held=1;assert(holdingCapture(50000));
    timing->held=0;assert(!holdingCapture(50000));
    puts("PASS adaptive break reserve, capture retention and stale helper recovery");
    for(int longBreak=0;longBreak<=1;longBreak++){
        resetInput();source=1;timing->held=0;timing->state=1;timing->len=200000;
        timing->updated=timing->readAt=50000;timing->pos=9750;
        pushAudio(seq,441000);
        checkBreak(50000,1,0);assert(!protectIntro && !timing->request);
        checkBreak(50000,1,1);assert(protectIntro==1 && !timing->request);
        unsigned mark=introFrame;
        ring[mark&(RING-1)]=(Frame){777,888};
        fill(bigA,NULL,bytes);assert(!peak(bigA,samples));
        timing->pos=11750;timing->updated=52000;
        pushAudio(seq,88200);checkBreak(52000,1,longBreak);
        if(longBreak){
            assert(timing->request);timing->held=1;timing->state=2;
            timing->updated=78000;checkBreak(78000,1,1);assert(freezeInput);
            timing->updated=78500;checkBreak(78500,1,0);
        }
        assert(protectIntro==2 && !timing->request);
        fill(bigA,bigB,bytes);
        assert(bigA[0]==777 && bigA[frames]==888 && cursor==mark+2*frames && !protectIntro);
        timing->state=1;timing->held=0;checkBreak(timing->updated,1,0);assert(!freezeInput);
    }
    puts("PASS native break detection, short/long breaks, first stereo frame preserved");
    resetInput();source=1;tuned=1;timing->len=240000;
    timing->pos=115000;timing->updated=90000;timing->state=0;
    pushAudio(seq,HZ);checkBreak(90000,1,1);assert(!timing->seek);
    timing->state=1;checkBreak(90000,1,1);
    assert(timing->seek && timing->seekLen==240000 && protectIntro==1);
    timing->seekAck=timing->seek;
    pushAudio(seq,HZ);timing->updated=91000;timing->pos=900;
    checkBreak(91000,1,1);assert(!timing->seek && introFrame==(unsigned)head-HZ);
    unsigned first=introFrame;ring[first&(RING-1)]=(Frame){777,888};
    timing->updated=91500;timing->pos=1400;pushAudio(seq,HZ/2);
    checkBreak(91500,1,0);assert(protectIntro==2);
    fill(bigA,NULL,bytes);assert(cursor==first);
    pushAudio(seq,frames);fill(bigA,NULL,bytes);
    assert(bigA[0]==777 && bigA[frames]==888 && cursor==first+frames);
    puts("PASS seek-to-zero, short break, preserved opening sample and manual pause guard");
    resetInput();source=1;pushAudio(seq,470000);
    musicMs=10000;untilSpeech=3000;untilMusic=0;cueAt=GetTickCount();
    fillWindow(bigA,NULL,bytes,12*HZ,1);
    assert(bigA[0]==880 && bigA[HZ-1]<10 && !bigA[HZ] && !bigA[frames+HZ]);
    untilMusic=3000;untilSpeech=0;introEpoch=epoch;introFrame=head-400000;protectIntro=1;
    ring[introFrame&(RING-1)]=(Frame){777,888};
    fillWindow(bigA,NULL,bytes,12*HZ,1);
    assert(!bigA[HZ-1] && bigA[HZ]==777 && bigA[frames+HZ]==888 && releasedEarly);
    assert(bigA[samples]==13579);
    puts("PASS predicted DJ edge and mid-block stereo return with intro intact");
    assert(MH_CreateHook(fakeConvert,onConvert,(LPVOID*)&originalConvert)==MH_OK);
    assert(MH_EnableHook(fakeConvert)==MH_OK);
    static float out[4097];
    static short scratch[4096];
    readers[0]=&r1;limitFrames[0]=0;mixHook=1;resetInput();source=1;liveLevel=100;timing->blocked=0;
    for(int k=0;k<470000;k++)seq[k]=(Frame){(short)(1000+k%16000),(short)(-1000-k%16000)};
    pushAudio(seq,470000);
    assert(decode(&r1,bigA,bigB,bytes));
    unsigned start=470000-RUNWAY;
    out[512]=12;
    convert(&r1,out,scratch,512);assert(!mixLeft && !mixRight && !out[0]);
    unsigned ff,ss;
    for(int i=0;i<32;i++){
        assert(identify(bigA+i,63,&ff,&ss) && ff==PLANE+(unsigned)i && ss==0);
        assert(!identify(bigA+i,62,&ff,&ss));
    }
    for(unsigned i=0;i<PLANE+800;i+=256){
        short *plane=i<PLANE?bigA:bigB;
        for(unsigned j=0;j<2;j++){
            memcpy(scratch,plane+j*PLANE+(i%PLANE),512);
            convert(&r1,out,scratch,256);
            for(unsigned k=0;k<256;k++){
                float ref=(j?seq[(start+i+k)%470000].r:seq[(start+i+k)%470000].l)*(1.f/32767.f);
                assert(fabsf(out[k]-ref)<0.00001f);
            }
        }
        pushAudio(seq+i,256);
    }
    assert(mixLeft==500 && mixRight==500 && mixStarve==0 && mixReset==1 && mixLag==250 && out[512]==12);
    printf("PASS mixer hook stereo, copied PCM, 1000 callbacks, block transition, queue=%ld ms, unmarked voices unchanged\n",mixLag);
    timing->gameHeld=1;timing->heartbeat=GetTickCount();
    LONG previousMisses=mixStarve;
    convert(&r1,out,bigB,256);
    assert(!out[0] && !out[255] && mixStarve==previousMisses);
    timing->gameHeld=0;
    puts("PASS menu recovery waits for audio without starving the mixer");
    mixHold=1;convert(&r1,out,bigB,256);assert(!out[0] && !out[255]);
    mixIntro=head-2*HZ;mixEpoch=epoch;mixIntroId++;mixHold=0;
    ring[(unsigned)mixIntro&(RING-1)]=(Frame){876,-765};
    convert(&r1,out,bigB,256);assert(fabsf(out[0]-876.f/32767)<0.00001f);
    convert(&r1,out,bigB+PLANE,256);assert(fabsf(out[0]+765.f/32767)<0.00001f);
    // Autoplay may start after the first GTA user stream is already open.
    readers[0]=NULL;timing->state=0;timing->active=1;timing->updated=0;
    assert(openReader(&handle,L"Liberty Air 03.mp3",42,0));
    assert(planMs==MAX_MS && timing->serial);
    readers[0]=&handle;serials[0]=timing->serial;duration[0]=MAX_MS;
    *len=900000;*trim=18000;
    mixLag=100;mixAt=mixLAt=mixRAt=100000;
    musicMs=25000;timing->len=180000;timing->pos=30000;timing->state=1;timing->updated=100000;
    updateBoundary(100000,1,0);adjustStation(stream);
    assert(*len==176550 && !*trim && !mixHold);
    timing->len=92000;timing->pos=0;musicMs+=1000;
    timing->updated=mixAt=mixLAt=mixRAt=101000;
    updateBoundary(101000,1,0);adjustStation(stream);
    assert(edgeSkips==1 && *len==119550 && !gateEnabled);
    timing->pos=90000;musicMs+=90000;
    timing->updated=mixAt=mixLAt=mixRAt=191000;
    updateBoundary(191000,1,0);assert(gateEnabled && !mixHold);
    unsigned savedAt=gateFrame;
    pushAudio(seq,2*HZ);timing->len=230000;timing->pos=0;
    timing->updated=mixAt=mixLAt=mixRAt=193000;
    updateBoundary(193000,1,0);assert(!mixHold && gateEnabled && edgeSkips==1);
    updateBoundary(193100,1,0);assert(mixHold && !timing->seek);
    updateBoundary(193500,1,1);assert(mixHold && !timing->request);
    pushAudio(seq,7*HZ);timing->pos=7000;timing->updated=200000;untilMusic=6000;tuned=1;
    updateBoundary(200000,1,1);assert(mixHold && timing->request);
    timing->held=1;timing->state=2;timing->heartbeat=200000;
    updateBoundary(200100,1,0);assert(mixHold && timing->request && freezeInput);
    updateBoundary(200200,1,1);assert(mixHold && !timing->seek);
    updateBoundary(200600,1,0);
    assert(!mixHold && !timing->request && !gateEnabled && (unsigned)mixIntro==savedAt && edgeReturns==1);
    updateBoundary(200700,1,0);assert(edgeReturns==1);
    gateFrame=savedAt+128;gateEpoch=epoch;gateEnabled=1;
    convert(&r1,out,bigB,256);
    assert(out[0]!=0 && out[127]!=0 && out[128]==0 && out[255]==0);
    gateEnabled=0;
    timing->held=0;timing->state=1;timing->pos=62000;timing->updated=201000;
    mixQueue=HZ/4;unsigned interrupted=(unsigned)head-HZ/4;
    updateBoundary(201000,1,1);
    assert(mixHold && !timing->seek && !timing->request && edge.mark==interrupted);
    updateBoundary(201500,1,0);
    assert(!mixHold && (unsigned)mixIntro==interrupted && !timing->seek && edgeReturns==2);
    puts("PASS unexpected DJ preserves current frame without pause or seek");
    puts("PASS late clock, live station cue, skip, natural rollover, sample cutoff, chained DJ/ad and single release");
    mixHook=0;
    convert(&r1,out,bigB,256);assert(out[0]==bigB[0]*(1.f/32767.f));
    puts("PASS speech mute, exact stereo intro, decoder fallback");
    static int many[1024],current,other;
    timing->active=0;source=0;
    assert(openReader(&current,L"Liberty Air 01.mp3",42,0));
    assert(openReader(&other,L"Liberty Air 02.mp3",42,0));
    int pinned=pinReader(&other);assert(pinned>=0);
    LONG baseBlocks=blocks,baseTracks=opens;
    for(int j=0;j<1024;j++){
        assert(openReader(&many[j],L"Liberty Air 04.mp3",42,0));
        assert(decode(&many[j],a,NULL,4096) && peak(a,2048)>0);
        assert(decode(&current,b,NULL,4096) && peak(b,2048)>0);
    }
    assert(blocks==baseBlocks+2048 && opens==baseTracks+1024 && recycled>=1008 && !fullTable);
    assert(readers[pinned]==&other);releaseReader(pinned);
    assert(decode(&many[0],a,NULL,4096) && !peak(a,2048));
    assert(openReader(&current,L"Other.mp3",42,0));
    assert(decode(&current,a,NULL,4096) && !peak(a,2048));
    assert(!openReader(&many[1023],L"Liberty Air 05.mp3",41,0));
    assert(pinReader(&many[1023])<0);
    for(int k=0;k<16;k++)assert(!pins[k]);
    printf("PASS 1024 unique readers, 2048 reads, active and pinned streams, failed opens and bypass, recycled=%ld full=%ld\n",recycled,fullTable);
    djMin=3;djMax=5;djSeed=97;
    for(int i=0;i<60;i++){newSet();assert(djGoal>=3 && djGoal<=5);}
    djGoal=3;songsDone=0;
    source=1;mixHook=1;timing->active=1;timing->blocked=0;timing->state=1;timing->serial=333;
    edge=(Boundary){0};mixLag=100;cueSerial=0;gateEnabled=mixHold=0;
    timing->len=180000;timing->pos=60000;musicMs=10000;
    #define STEP_RADIO(t) do{timing->updated=mixAt=mixLAt=mixRAt=(t);updateBoundary((t),1,0);}while(0)
    STEP_RADIO(10000);assert(!gateEnabled && !cueSerial);
    timing->pos=500;timing->len=140000;musicMs=11000;
    STEP_RADIO(11000);assert(!songsDone && !cueSerial);
    timing->pos=139000;musicMs=149500;STEP_RADIO(149500);
    assert(!gateEnabled && !cueSerial);
    timing->pos=0;musicMs=150500;STEP_RADIO(150500);
    assert(songsDone==1 && !gateEnabled && !cueSerial);
    timing->pos=0;timing->len=175000;musicMs=290500;STEP_RADIO(290500);
    assert(songsDone==2 && cueSerial==333 && !gateEnabled);
    timing->pos=174000;musicMs=464500;STEP_RADIO(464500);
    assert(gateEnabled && cueSerial==333);
    puts("PASS 3-5 song range, skip excluded, two continuous transitions and scheduled third ending");
    // At the old 15-minute cutoff, keep the remaining 80 seconds audible.
    edge=(Boundary){0};disarm();cueSerial=0;musicMs=899000;
    timing->len=180000;timing->pos=100000;songsDone=0;
    STEP_RADIO(500000);assert(!gateEnabled && !cueSerial && !mixHold);
    songsDone=2;STEP_RADIO(500000);
    assert(cueSerial==333 && cueDuration==980550 && !gateEnabled);
    serials[0]=333;duration[0]=MAX_MS;readers[0]=&handle;
    *len=MAX_MS;*trim=0;adjustStation(stream);assert(*len==980550);
    timing->pos=0;timing->len=320000;musicMs=900000;
    STEP_RADIO(501000);assert(cueDuration==1221550 && !gateEnabled);
    updateBoundary(502000,1,0);assert(!cueSerial && !gateEnabled);
    adjustStation(stream);assert(*len==MAX_MS);
    WIN32_FILE_ATTRIBUTE_DATA attrs;
    assert(GetFileAttributesExW(L"trial.mp3",GetFileExInfoStandard,&attrs));
    assert(attrs.nFileSizeLow>=43200000 && attrs.nFileSizeLow<43201000);
    puts("PASS 45-minute backing, old cutoff, late skip, stale cue withdrawal");
    XINPUT_GAMEPAD pad={0};pad.sThumbRX=32000;assert(!padCommand(&pad));
    pad.wButtons=XINPUT_GAMEPAD_DPAD_DOWN;assert(padCommand(&pad)==2);
    pad.sThumbRX=-31000;assert(padCommand(&pad)==1);pad.sThumbRX=0;
    pad.sThumbRY=-32000;assert(padCommand(&pad)==3);
    pad.sThumbRY=30000;assert(!padCommand(&pad));
    wchar_t lineTest[48];shortLine(lineTest,L"Track~a%0123456789",12);
    assert(!wcscmp(lineTest,L"Track a 0..."));
    puts("PASS controller chord, HUD format filtering and truncation");
    checkReceiver();
    checkDisplay();
    BYTE entry[40]={0xe9},relay[40]={0xe9};
    HMODULE own=GetModuleHandleW(NULL);
    DWORD dest=(DWORD)(uintptr_t)fakeAsk-(DWORD)(uintptr_t)(relay+5);
    memcpy(relay+1,&dest,4);
    dest=(DWORD)(uintptr_t)relay-(DWORD)(uintptr_t)(entry+5);
    memcpy(entry+1,&dest,4);
    assert(ownedJump(entry,own)==3 && ownedJump(relay,own)==2);
    assert(!ownedJump(entry,GetModuleHandleW(L"kernel32.dll")));
    assert(menuImplementation(entry,relay,own,0x400000)==2);
    assert(menuImplementation(entry,relay,NULL,0x400000)==0);
    assert(menuImplementation(relay,relay,NULL,0x400000)==3);
    DWORD loop=(DWORD)-5;
    memcpy(entry+1,&loop,4);assert(!menuRedirect(entry));
    relay[0]=0x90;assert(!ownedJump(entry,own));
    puts("PASS third-party handler detection and invalid redirect rejection");
    liveLevel=360;
    assert(adjustGain(1000,1) && liveLevel==380);
    assert(!adjustGain(1300,1) && liveLevel==380);
    assert(adjustGain(1450,1) && liveLevel==400);
    assert(!adjustGain(1650,1) && liveLevel==400);
    assert(adjustGain(1660,-1) && liveLevel==380);
    adjustGain(1670,0);liveLevel=10;assert(adjustGain(1680,-1) && !liveLevel);
    assert(!adjustGain(2500,-1) && !liveLevel);
    puts("PASS direct and relay ownership, unknown jump rejection, volume step, hold, reverse and limits");
    assert(MH_Uninitialize()==MH_OK);
    printf("PASS 32-bit thiscall, decoder dispatch, generated signal, bypass, file scope, scan, stereo, bounds. callbacks=%d\n",visits);
    return 0;
}




