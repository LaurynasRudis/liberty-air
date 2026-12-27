#pragma once
static int testCurrent,testFillCount;
static AirPage mockScreens[73];
static AirOption * __thiscall mockAppend(AirOptions *a,int unused){
    assert(unused==0);
    if(a->count==a->capacity){
        a->capacity+=16;
        a->data=realloc(a->data,a->capacity*sizeof(AirOption));assert(a->data);
    }
    return &a->data[a->count++];
}
static int __cdecl mockFill(int menu){testFillCount++;return menu+100;}
static const wchar_t* __cdecl mockValue(int menu,int page,int col,int row){return L"Existing option";}
static BYTE __cdecl mockScroll(int row,int accepted,int dir,BYTE *adj){*adj=1;return dir!=0;}
static int testMenus(int snapshots){
    wchar_t folder[MAX_PATH];assert(GetTempPathW(MAX_PATH,folder) && GetTempFileNameW(folder,L"LAM",0,menuPath));
    audioPages=mockScreens;currentPage=&testCurrent;appendAudio=mockAppend;menuReady=1;
    previousFill=mockFill;previousValue=mockValue;previousScroll=mockScroll;
    initPlayerMenu(0);
    autoplay=1;zitReady=1;djMin=3;djMax=5;liveLevel=220;
    assert(fillAudio(4)==104 && !menuFills);
    int rows[2]={14,13};if(snapshots>=2){rows[0]=12;rows[1]=11;}
    int start[2];
    for(int k=0;k<2;k++){
        int id=k?60:7;testCurrent=id;
        AirPage *page=mockScreens+id;strcpy(page->header,"MH_AUD");
        AirOptions *a=&page->options;
        a->capacity=16;a->count=rows[k];
        a->data=calloc(16,sizeof(AirOption));assert(a->data);
        int n=a->count;
        if(snapshots==1||snapshots==3){
            FILE *f=fopen(snapshots==3?(k?"stock60.bin":"stock7.bin"):(k?"layout60.bin":"layout7.bin"),"rb");assert(f);
            assert(fread(a->data,sizeof(AirOption),n,f)==n);fclose(f);
        }else{
            strcpy(a->data[0].label,"MO_SFX");strcpy(a->data[1].label,"MO_MUS");a->data[n-1].action=46;
        }
        AirOption old[16];memcpy(old,a->data,n*sizeof(AirOption));
        a->data[n-1].action=0;assert(!addAudioRows(id));a->data[n-1].action=46;
        assert(fillAudio(0)==100 && fillAudio(0)==100);
        const int spacer=(n<14);
        start[k]=n-1+spacer;
        assert(a->count==n+LA_COUNT+spacer && a->count<=29 && a->capacity==32);
        assert(!memcmp(old,a->data,(n-1)*sizeof(AirOption)));
        assert(!memcmp(old+n-1,a->data+a->count-1,sizeof(AirOption)));
        BYTE adjusted=0;
        assert(scrollAudio(0,-92,1,&adjusted)==1 && adjusted==1);
        assert(!wcscmp(showAudio(0,id,1,1),L"Existing option"));
        assert(audioRow(id,-1)<0 && audioRow(id,a->count)<0);
        if(spacer)assert(audioRow(id,n-1)<0 && a->data[n-1].display==100);
        assert(audioRow(id,a->count-2)==LA_RESET);
        int original=n;
        n=start[k];
        for(int i=0;i<LA_COUNT;i++){
            assert(audioRow(id,n+i)==i && wcslen(showAudio(0,id,1,n+i))>0);
            if(i==LA_PICK){
                browseAt=0;
                assert(!scrollAudio(n+i,-92,-1,&adjusted)&&!pickerState);
                assert(!scrollAudio(n+i,-92,1,&adjusted)&&pickerState==PICK_REQUESTED);
                LONG prior=chosenPlayer;
                editRadio(LA_APP,1);assert(chosenPlayer==prior);
                pickerState=PICK_IDLE;
                continue;
            }
            if(i==LA_RESET||i==LA_OUTPUT)continue;
            assert(!scrollAudio(n+i,-92,0,&adjusted));
            wchar_t oldText[40];wcscpy(oldText,showAudio(0,id,1,n+i));
            assert(!scrollAudio(n+i,-92,1,&adjusted));
            assert(wcscmp(showAudio(0,id,1,n+i),oldText));
            assert(!scrollAudio(n+i,-92,-1,&adjusted));
            assert(!wcscmp(showAudio(0,id,1,n+i),oldText));
        }
        assert(!scrollAudio(n+LA_RESET,0,1,&adjusted) && resetArmed());
        assert(!scrollAudio(n+LA_GAIN,0,1,&adjusted) && liveLevel==240 && !resetArmed());
        assert(!scrollAudio(n+LA_RESET,-92,-1,&adjusted) && liveLevel==240);
        assert(!scrollAudio(n+LA_RESET,-92,1,&adjusted) && !scrollAudio(n+LA_RESET,-92,-1,&adjusted) && liveLevel==220);
        assert(!menuFailures && GetPrivateProfileIntW(L"Radio",L"StereoOpacity",0,menuPath)==70);
        assert(rdsMode==1 && GetPrivateProfileIntW(L"Radio",L"RDS",0,menuPath)==1);
        if(k==0)editRadio(LA_POS,1);
        else assert(!wcscmp(showAudio(0,7,1,start[0]+LA_POS),L"Lower Right"));
        printf("PASS %s page %d, %d original entries, %d new controls, original rows and end marker intact\n",
               snapshots>=2?"stock":snapshots?"FusionFix":"synthetic",id,original,LA_COUNT);
    }
    testCurrent=7;editRadio(LA_STAY,1);
    assert(!wcscmp(showAudio(0,60,1,start[1]+LA_STAY),L"Always On"));
    assert(GetPrivateProfileIntW(L"Radio",L"RDS",0,menuPath)==2);
    testCurrent=7;editRadio(LA_POS,-1);
    assert(!wcscmp(showAudio(0,60,1,start[1]+LA_POS),L"Bottom Center"));
    assert(GetPrivateProfileIntW(L"Radio",L"StereoPosition",-1,menuPath)==5);
    assert(parsePlayer("10")==10 && parsePlayer("8")==8 && parsePlayer("9")==9);
    assert(parsePlayer("11")==-1 && parsePlayer("1x")==-1 && parsePlayer("01")==-1 && parsePlayer("-1")==-1);
    for(int old=4;old<=7;old++){
        initPlayerMenu(old);
        assert(nextPlayer(3,1)==old && nextPlayer(old,-1)==3);
    }
    initPlayerMenu(0);
    int expected[]={0,2,9,10,1,3,8};
    int playerChoices=playerCount();
    assert(playerChoices==(customFile[0]?7:6));
    for(int j=1;j<=playerChoices;j++){
        editRadio(LA_APP,1);
        assert(chosenPlayer==expected[j%playerChoices] && nextPlayer(chosenPlayer,-1)==expected[j-1]);
        assert(GetPrivateProfileIntW(L"Radio",L"MusicApp",-1,menuPath)==chosenPlayer);
        assert(!wcscmp(showAudio(0,60,1,start[1]+LA_APP),chosenPlayer==CUSTOM_PLAYER?customCaption:players[chosenPlayer].label));
    }
    if(customFile[0]){
        LONG original=openPlayer;
        editRadio(LA_APP,-1);assert(chosenPlayer==CUSTOM_PLAYER);
        editRadio(LA_OPEN,1);assert(openCustom && openPlayer==original);
        assert(GetPrivateProfileIntW(L"Radio",L"OpenCustomApp",-1,menuPath)==1);
        editRadio(LA_APP,1);assert(chosenPlayer==0);
    }
    assert(!strcmp(menuNames[LA_OUTPUT],"Output Status"));
    routeStatus=ROUTE_ON;editRadio(LA_OUTPUT,1);assert(!wcscmp(radioSetting(LA_OUTPUT),L"Routed"));
    routeStatus=ROUTE_MISSING;editRadio(LA_OUTPUT,1);
    assert(!wcscmp(radioSetting(LA_OUTPUT),L"No output"));
    assert(sinkName(L"CABLE Input (VB-Audio Virtual Cable)"));
    assert(sinkName(L"Speakers (Liberty Air Silent Output)"));
    assert(!sinkName(L"Speakers (Realtek Audio)")&&!sinkName(L"CABLE Output (VB-Audio Virtual Cable)")&&!sinkName(NULL));
    saveRadioNumber(L"OutputMode",1);loadSink(menuPath);
    assert(!chosenSink(NULL,L"other"));
    assert(WritePrivateProfileStringW(L"Radio",L"OutputDeviceId",L"saved-device",menuPath));
    loadSink(menuPath);
    assert(chosenSink(NULL,L"SAVED-device")&&!chosenSink(NULL,L"other-device"));
    saveRadioNumber(L"OutputMode",7);loadSink(menuPath);
    assert(!chosenSink(NULL,L"saved-device"));
    puts("PASS manual device ID pinning, missing and malformed settings");
    // A mod has inserted a same-name control ahead of the original sliders.
    AirOptions *shared=&mockScreens[7].options;
    for(int count=4;count<=32;count++){
        memset(shared->data,0,32*sizeof(AirOption));
        shared->count=count;
        shared->data[0].action=1;shared->data[0].scaler=2;
        strcpy(shared->data[0].label,"Music App");
        strcpy(shared->data[1].label,"MO_MUS");
        shared->data[count-1].action=46;
        assert(!addAudioRows(7));
        strcpy(shared->data[2].label,"MO_SFX");
        AirOption before[32];memcpy(before,shared->data,sizeof(before));
        assert(fillAudio(8)==108 && fillAudio(8)==108);
        int total=count+LA_COUNT+(count<14);
        assert(shared->count==(total>32?32:total));
        assert(!memcmp(before,shared->data,(count-1)*sizeof(AirOption)));
        assert(shared->data[shared->count-1].action==46);
        assert(!wcscmp(showAudio(8,7,1,0),L"Existing option"));
        BYTE adjusted=0;
        assert(scrollAudio(0,-92,1,&adjusted)==1 && adjusted && !chosenPlayer);
        if(count>32-LA_COUNT && count<32)assert(audioRow(7,count-1)==LA_APP);
        int apps=0;
        for(int j=0;j<shared->count;j++)apps+=audioRow(7,j)==LA_APP;
        assert(apps==(count<32));
    }
    puts("PASS reordered sliders, duplicate names, third-party input and 4-32 occupied slots");
    assert(DeleteFileW(menuPath));
    free(mockScreens[7].options.data);free(mockScreens[60].options.data);
    puts("PASS shared menu edits, wraparound, INI save, duplicate prevention, reset confirmation and input delegation");
    return 0;
}
