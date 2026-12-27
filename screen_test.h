#pragma once
static void waitAtlas(HANDLE helper){
    DWORD begin=GetTickCount();
    while(display->ready!=screenSerial && GetTickCount()-begin<5000){
        if(WaitForSingleObject(helper,5)!=WAIT_TIMEOUT){DWORD code=0;GetExitCodeProcess(helper,&code);fprintf(stderr,"Helper exit %08lx\n",code);abort();}
    }
    assert(display->ready==screenSerial && display->width>0);
}
static int testScreen(char *root){
    wchar_t file[MAX_PATH];GetModuleFileNameW(NULL,file,MAX_PATH);
    assert(openDisplay());HANDLE helper=launchHelper(file,L"LibertyAirScreen.exe");assert(helper);
    screenAlive=1;rdsMode=1;screenMs=6500;
    // Reproduce slow text replacement on an older song, after a volume
    // notice, vehicle change or app resume. Never substitute native text.
    screenAlive=0;assert(digitalOwnsHud());
    screenAlive=1;
    for(int mode=1;mode<=2;mode++){
        rdsMode=mode;
        DWORD old=GetTickCount()-5000;
        requestPanel(L"LIBERTY AIR",L"Old",L"Song",old,0);
        assert(digitalOwnsHud());
        requestPanel(L"LIBERTY AIR",L"Old",L"Song",GetTickCount(),1);
        assert(digitalOwnsHud());
        requestPanel(L"LIBERTY AIR",L"Old",L"Song",old,0);
        assert(screenReady!=screenSerial && (DWORD)(GetTickCount()-screenAt)>650 && digitalOwnsHud());
        waitAtlas(helper);assert(digitalOwnsHud());
    }
    digitalFailed=1;assert(!digitalOwnsHud());digitalFailed=0;
    screenOn=0;assert(!digitalOwnsHud());screenOn=1;
    rdsMode=0;assert(!digitalOwnsHud());rdsMode=1;
    puts("PASS no amber fallback during startup, aged song, volume return or pending digital render");
    requestPanel(L"LIBERTY AIR   /   RDS",L"CELTIC FROST",L"Inner Sanctum",GetTickCount(),0);
    waitAtlas(helper);
    assert(!wcscmp(display->artist,L"CELTIC FROST") && !wcscmp(display->title,L"Inner Sanctum"));
    printf("Atlas width=%ld\n",display->width);fflush(stdout);
    assert(display->width>=800 && display->width<1500);
    char path[MAX_PATH];snprintf(path,sizeof path,"%s\\vulkan.dll",root);
    HMODULE lib=LoadLibraryA(path);assert(lib);
    IDirect3D9 *(WINAPI *make)(UINT)=(void*)GetProcAddress(lib,"Direct3DCreate9");assert(make);
    IDirect3D9 *api=make(D3D_SDK_VERSION);assert(api);
    HWND wnd=CreateWindowExW(0,L"STATIC",L"Liberty Air offscreen",WS_POPUP,0,0,3440,1440,NULL,NULL,GetModuleHandleW(NULL),NULL);
    assert(wnd);
    D3DPRESENT_PARAMETERS pp={0};
    pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=wnd;
    pp.BackBufferWidth=3440;pp.BackBufferHeight=1440;pp.BackBufferFormat=D3DFMT_X8R8G8B8;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    IDirect3DDevice9 *d=NULL;
    HRESULT hr=IDirect3D9_CreateDevice(api,0,D3DDEVTYPE_HAL,wnd,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d);
    printf("D3D9 device status %08lx\n",(DWORD)hr);fflush(stdout);assert(SUCCEEDED(hr));
    imageBase=calloc(1,0x1500000);assert(imageBase);
    *GAME(0x6182e8)=0xa1;
    *(DWORD*)GAME(0x6182e9)=(DWORD)(uintptr_t)GAME(0x17ed8d8);
    *(IDirect3DDevice9**)GAME(0x17ed8d8)=d;
    memcpy(GAME(0x6182f7),"\xff\x91\xe4\x00\x00\x00",6);
    assert(MH_Initialize()==MH_OK);
    for(int slot=17;slot<=57;slot+=slot==17?25:15){
        void *fn=((void**)d->lpVtbl)[slot];HMODULE mod=NULL;char name[512];
        GetModuleHandleExA(6,(LPCSTR)fn,&mod);GetModuleFileNameA(mod,name,512);
        printf("slot=%d match=%d path=%s\n",slot,dxOwner(fn),name);
    }
    DWORD direct=0,wrapper=0,table=0;
    assert(resolveScreen((DWORD)(uintptr_t)d,&direct,&wrapper)==1 && !wrapper);
    DWORD outer=(DWORD)(uintptr_t)GAME(0x18dc2b8);
    DWORD proxy=(DWORD)(uintptr_t)GAME(0xfca26c);
    *(DWORD*)GAME(0x17ed8d8)=outer;
    *(DWORD*)(uintptr_t)outer=proxy;
    assert(resolveScreen(outer,&table,&wrapper)==-4);
    ((DWORD*)(uintptr_t)proxy)[17]=(DWORD)(uintptr_t)GAME(0x4212f0);
    ((DWORD*)(uintptr_t)proxy)[42]=(DWORD)(uintptr_t)GAME(0x421770);
    assert(resolveScreen(outer,&table,&wrapper)==0);
    *(IDirect3DDevice9**)(uintptr_t)(outer+0x11ac)=d;
    assert(resolveScreen(outer,&table,&wrapper)==1 && table==direct && wrapper==outer);
    puts("PASS verified CE proxy layout, uninitialized device, invalid proxy and direct route");
    int status=connectScreen();printf("Screen hooks=%d\n",status);fflush(stdout);assert(status>0);
    assert(screenWrapper==outer && isScreenDevice(d) && !isScreenDevice((IDirect3DDevice9*)(uintptr_t)outer));
    float sx,sy,ss;
    for(int width=2560;width<=3440;width+=880){
        ss=placeStereo(width,1440,&sx,&sy);
        assert(sx>width*.7f && sy>1000 && sy+232*ss<1170 && sx+1200*ss<width*.97f);
        printf("PASS %dx1440 position %.0f %.0f, %.0f x %.0f\\n",width,sx,sy,1200*ss,232*ss);
        stereoPosition=1;ss=placeStereo(width,1440,&sx,&sy);
        assert(sx<width*.05f && sy+232*ss<1070);stereoPosition=0;
    }
    wchar_t dir[MAX_PATH],ini[MAX_PATH];
    assert(GetTempPathW(MAX_PATH,dir) && GetTempFileNameW(dir,L"LAP",0,ini));
    loadLayout(ini);assert(stereoVisible && stereoPosition==0);
    for(int pos=0;pos<6;pos++){
        assert(stereoPosition==pos);
        ss=placeStereo(3440,1440,&sx,&sy);
        assert(sx>=0 && sy>=0 && sx+1200*ss<3440 && sy+232*ss<1440);
        assert(layoutKeys(ini,500,0,1)==2);
        assert(!layoutKeys(ini,600,0,1));
        layoutKeys(ini,700,0,0);loadLayout(ini);
    }
    assert(!stereoPosition && layoutKeys(ini,800,1,0)==1);
    loadLayout(ini);assert(!stereoVisible && !stereoPreview);
    screenAt=GetTickCount()-500;screenStamp=GetTickCount();composite(d,0);assert(!screenDraws);
    layoutKeys(ini,900,0,0);assert(layoutKeys(ini,1000,1,0)==1);
    loadLayout(ini);assert(stereoVisible && stereoPreview==1000);
    assert(DeleteFileW(ini));
    puts("PASS six positions, hotkey hold, saved toggle and suppressed drawing");
    DWORD bg=0xff4a5766;
    assert(SUCCEEDED(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,bg,1,0)));
    IDirect3DDevice9_SetRenderState(d,D3DRS_ALPHABLENDENABLE,0);
    screenAt=GetTickCount()-500;screenStamp=GetTickCount();
    lastPresent=GetTickCount();composite(d,0);
    printf("Draws=%ld errors=%ld\n",screenDraws,screenErrors);fflush(stdout);assert(screenDraws==1);
    DWORD blend=1;IDirect3DDevice9_GetRenderState(d,D3DRS_ALPHABLENDENABLE,&blend);assert(blend==0);
    IDirect3DSurface9 *back=NULL,*copy=NULL;
    assert(SUCCEEDED(IDirect3DDevice9_GetBackBuffer(d,0,0,D3DBACKBUFFER_TYPE_MONO,&back)));
    assert(SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(d,3440,1440,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL)));
    assert(SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(d,back,copy)));
    D3DLOCKED_RECT lock;
    assert(SUCCEEDED(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY)));
    FILE *f=fopen("digital.bmp","wb");assert(f);
    BITMAPFILEHEADER fh={0x4d42,54+640*156*4,0,0,54};
    BITMAPINFOHEADER ih={sizeof(ih),640,-156,1,32,BI_RGB,640*156*4};
    fwrite(&fh,1,sizeof fh,f);fwrite(&ih,1,sizeof ih,f);
    int amber=0;
    assert((*(DWORD*)((BYTE*)lock.pBits+lock.Pitch*210+1720*4)&0xffffff)==(bg&0xffffff));
    for(int y=1032;y<1188;y++){
        DWORD *line=(DWORD*)((BYTE*)lock.pBits+lock.Pitch*y)+2712;
        fwrite(line,4,640,f);
        if(y>1090)for(int i=0;i<640;i++)if(((line[i]>>16)&255)>190 && (line[i]&255)<160)amber++;
    }
    fclose(f);assert(amber>500);
    IDirect3DSurface9_UnlockRect(copy);IDirect3DSurface9_Release(copy);IDirect3DSurface9_Release(back);
    requestPanel(L"LIBERTY AIR   /   RDS",L"The Algonquin Club",L"Three Miles to the East River (Late Mix)",GetTickCount(),0);
    waitAtlas(helper);assert(display->width>2048);
    screenAt=GetTickCount()-7100;screenStamp=GetTickCount();
    IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL);
    assert(screenPresents==1 && screenDraws==2 && !screenErrors);
    screenStamp=0;IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL);assert(screenDraws==2);
    assert(SUCCEEDED(IDirect3DDevice9_Reset(d,&pp)));
    screenStamp=GetTickCount();screenAt=screenStamp-400;
    IDirect3DDevice9_Present(d,NULL,NULL,NULL,NULL);assert(screenDraws==3);
    lastPresent=0;screenStamp=GetTickCount();screenAt=screenStamp-400;
    assert(SUCCEEDED(IDirect3DDevice9_BeginScene(d)));
    assert(SUCCEEDED(IDirect3DDevice9_EndScene(d)));
    assert(screenDraws==4 && screenEnds && !screenErrors);
    // Capture the real DXVK output at 80% scale and 70% opacity.
    // Two times use the same texture to verify the hands move independently.
    assert(SUCCEEDED(IDirect3DDevice9_GetBackBuffer(d,0,0,D3DBACKBUFFER_TYPE_MONO,&back)));
    assert(SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(d,3440,1440,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&copy,NULL)));
    rdsMode=2;
    LONG before=0;
    for(int k=0;k<4;k++){
        stereoTier=k>2?2:k;dialTime=k==3?15*60+30:10*60+10;
        if(k<3){
            requestPanel(L"LIBERTY AIR   /   RDS",L"Daft Punk",L"Digital Love",GetTickCount(),0);
            waitAtlas(helper);assert(display->tier==stereoTier);before=screenSerial;
        }
        assert(SUCCEEDED(IDirect3DDevice9_Clear(d,0,NULL,D3DCLEAR_TARGET,bg,1,0)));
        assert(atlasUpload(d,screenSerial));
        assert(SUCCEEDED(IDirect3DDevice9_BeginScene(d)));
        assert(SUCCEEDED(paintScreen(d,3440,1440,0,255,display->width)));
        lastPresent=GetTickCount();screenStamp=0;
        assert(SUCCEEDED(IDirect3DDevice9_EndScene(d)));
        assert(SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(d,back,copy)));
        assert(SUCCEEDED(IDirect3DSurface9_LockRect(copy,&lock,NULL,D3DLOCK_READONLY)));
        char out[32];snprintf(out,sizeof out,"tier%d.bmp",k);
        f=fopen(out,"wb");assert(f);fwrite(&fh,1,sizeof fh,f);fwrite(&ih,1,sizeof ih,f);
        static DWORD first[156][640];int changed=0,other=0;
        for(int y=0;y<156;y++){
            DWORD *line=(DWORD*)((BYTE*)lock.pBits+lock.Pitch*(1032+y))+2712;
            fwrite(line,4,640,f);
            if(k==2)memcpy(first[y],line,sizeof first[y]);
            if(k==3)for(int x=0;x<640;x++)if(first[y][x]!=line[x]){
                if(x>=57 && x<136 && y>=40 && y<117)changed++;else other++;
            }
        }
        fclose(f);IDirect3DSurface9_UnlockRect(copy);
        if(k==3){printf("Clock changed %d pixels, outside %d\n",changed,other);assert(before==screenSerial && changed>40 && !other);}
    }
    IDirect3DSurface9_Release(copy);IDirect3DSurface9_Release(back);
    for(int k=0;k<3;k++){
        stereoTier=k;
        requestPanel(L"LIBERTY AIR",L"A",L"B",GetTickCount(),0);waitAtlas(helper);
        assert(display->width<860 && !display->stationary);
        requestPanel(L"LIBERTY AIR",L"",L"ON AIR",GetTickCount(),0);waitAtlas(helper);assert(display->stationary);
        wchar_t full[96];wmemset(full,L'W',90);full[90]=0;
        requestPanel(L"Liberty City Hardcore",full,full,GetTickCount(),0);waitAtlas(helper);
        assert(display->width>4500 && display->width<=10240);
    }
    puts("PASS DXVK factory tiers, two clock times, stationary break, short and long titles");
    assert(MH_Uninitialize()==MH_OK);
    IDirect3DTexture9_Release(screenTexture);IDirect3DDevice9_Release(d);IDirect3D9_Release(api);
    DestroyWindow(wnd);CloseHandle(helper);
    puts("PASS DXVK panel, GPU readback, long scroll, HUD hidden, state restore and device reset");
    return 0;
}
