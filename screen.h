#pragma once
#include <d3d9.h>
#define PANEL_W 2048
#define PANEL_H 768
typedef struct {
    volatile LONG request,ready,width;
    volatile LONG opacity;
    volatile LONG tier,stationary;
    BYTE pad[8];
    wchar_t station[96],artist[96],title[96];
    BYTE spare[416];
    DWORD pixels[PANEL_H][PANEL_W];
} DisplayMap;
_Static_assert(offsetof(DisplayMap,pixels)==1024,"panel layout");
static DisplayMap *display;
static HANDLE screenMapping;
static int screenOn=1;
static volatile LONG stereoOpacity=70;
static volatile LONG screenPresents,screenDraws,screenErrors,screenAt,screenSerial,screenStamp,screenVolume,screenReady,screenAlive;
static DWORD screenMs;
static int openDisplay(void){
    wchar_t key[80];swprintf(key,80,L"Local\\LibertyAirScreen_%lu",GetCurrentProcessId());
    HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,sizeof(DisplayMap),key);
    if(!h)return 0;
    if(GetLastError()!=ERROR_ALREADY_EXISTS)display=MapViewOfFile(h,FILE_MAP_ALL_ACCESS,0,0,sizeof(DisplayMap));
    if(!display){CloseHandle(h);return 0;}
    screenMapping=h;return 1;
}
static void requestPanel(const wchar_t *header,const wchar_t *artist,const wchar_t *title,DWORD at,int volume){
    wchar_t name[96]={0},who[96]={0},song[96]={0};
    shortLine(name,header,92);shortLine(who,artist,90);shortLine(song,title,90);
    wchar_t *suffix=wcsstr(name,L"   /   RDS");if(suffix)*suffix=0;
    if(!wcscmp(name,L"RDS")){
        wcscpy(name,song);wcscpy(song,L"ON AIR");
    }else if(!who[0] && wcscmp(name,L"LIBERTY AIR") && !volume){
        wchar_t *sep=wcsstr(song,L": ");
        if(sep && sep!=song && sep[2]){
            *sep=0;wcscpy(who,song);
            memmove(song,sep+2,(wcslen(sep+2)+1)*sizeof(wchar_t));
        }
    }
    if(volume==1)swprintf(song,96,L"VOL  %ld / 400",liveLevel);
    LONG tier=stereoTier;
    int still=volume || (!who[0] && !wcscmp(song,L"ON AIR"));
    if(display->tier!=tier || display->stationary!=still || display->opacity!=stereoOpacity || (DWORD)screenAt!=at || wcscmp(display->station,name) || wcscmp(display->artist,who) || wcscmp(display->title,song)){
        InterlockedIncrement(&display->request);
        display->opacity=stereoOpacity;
        display->tier=tier;display->stationary=still;
        memcpy(display->station,name,sizeof name);memcpy(display->artist,who,sizeof who);memcpy(display->title,song,sizeof song);
        screenVolume=volume;screenAt=at;
        InterlockedExchange(&screenSerial,InterlockedIncrement(&display->request));
    }
    InterlockedExchange(&screenStamp,GetTickCount());
}
typedef struct {float x,y,z,rhw;DWORD color;float u,v;} StereoVertex;
static StereoVertex vertex(float x,float y,float u,float v,int alpha){
    StereoVertex q={x-.5f,y-.5f,0,1,(DWORD)alpha*0x01010101u,u/PANEL_W,v/PANEL_H};return q;
}
static HRESULT panelQuad(IDirect3DDevice9 *d,float x,float y,float w,float h,float u,float v,float tw,float th,int a,int b){
    StereoVertex q[4]={vertex(x,y,u,v,a),vertex(x+w,y,u+tw,v,b),vertex(x,y+h,u,v+th,a),vertex(x+w,y+h,u+tw,v+th,b)};
    return IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,q,sizeof(q[0]));
}
static IDirect3DTexture9 *screenTexture;
static IDirect3DDevice9 *screenDevice;
static LONG uploaded;
static int atlasUpload(IDirect3DDevice9 *d,LONG serial){
    if(screenDevice!=d){
        if(screenTexture)IDirect3DTexture9_Release(screenTexture);
        screenTexture=NULL;screenDevice=d;uploaded=0;
    }
    if(screenTexture && uploaded==serial)return 1;
    if(!screenTexture && FAILED(IDirect3DDevice9_CreateTexture(d,PANEL_W,PANEL_H,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&screenTexture,NULL)))return 0;
    D3DLOCKED_RECT box;
    if(FAILED(IDirect3DTexture9_LockRect(screenTexture,0,&box,NULL,0)))return 0;
    int rows=240+((display->width+2047)/2048)*100;
    if(rows<240 || rows>PANEL_H)rows=PANEL_H;
    for(int y=0;y<rows;y++)memcpy((BYTE*)box.pBits+y*box.Pitch,display->pixels[y],PANEL_W*4);
    HRESULT hr=IDirect3DTexture9_UnlockRect(screenTexture,0);
    MemoryBarrier();
    if(FAILED(hr) || display->ready!=serial || display->request!=serial){uploaded=0;return 0;}
    uploaded=serial;return 1;
}
static int screenScroll(DWORD age,int width,float *offset,int volume){
    DWORD step=(DWORD)rdsSpeed;
    if(width<1 || width>10240 || !step)return 0;
    DWORD length=(width*step+41)/42+500;
    if(length<screenMs)length=screenMs;
    if(volume)length=volume==1?1600:1650;
    int fade=volume || rdsMode!=2;
    if(fade && age>=length)return 0;
    *offset=volume?0:(float)(((unsigned long long)age*42)%(width*step))/step;
    return !volume && age<180?age*255/180:fade && length-age<400?(length-age)*255/400:255;
}
static HRESULT dialHand(IDirect3DDevice9 *d,float x,float y,float s,float angle,int u,int alpha){
    float ca=cosf(angle),sa=sinf(angle);
    StereoVertex q[4];
    for(int i=0;i<4;i++){
        int dx=(i&1)?80:-80,dy=(i&2)?80:-80;
        q[i]=vertex(x+s*(132+dx*ca-dy*sa),y+s*(116+dx*sa+dy*ca),u+80+dx,80+dy,alpha);
    }
    return IDirect3DDevice9_DrawPrimitiveUP(d,D3DPT_TRIANGLESTRIP,2,q,sizeof(q[0]));
}
// Stay inside the HUD safe area. Reserve the lower band for location and car names.
static volatile LONG stereoVisible=1,stereoPosition=0,stereoPreview;
static volatile LONG stereoScale=80;
static const wchar_t *const positions[]={L"LOWER RIGHT",L"LOWER LEFT",L"UPPER LEFT",L"UPPER RIGHT",L"TOP CENTER",L"BOTTOM CENTER"};
static float placeStereo(UINT w,UINT h,float *x,float *y){
    float s=fminf(h/2400.f,w/1500.f)*stereoScale/100.f;
    float margin=roundf(w*.035f);
    int pos=stereoPosition;
    *x=pos==1 || pos==2?margin:pos>=4?roundf(w*.5f-600*s):roundf(w-margin-1200*s);
    *y=pos>=2 && pos<=4?roundf(h*(pos==4?.123f:.155f)):
        roundf(h*(pos==1?.735f:.81f)-232*s);
    return s;
}
static void loadLayout(const wchar_t *ini){
    stereoVisible=GetPrivateProfileIntW(L"Radio",L"ShowRadioScreen",1,ini)!=0;
    int legacy=GetPrivateProfileIntW(L"Radio",L"StereoLeft",0,ini)==1;
    int pos=GetPrivateProfileIntW(L"Radio",L"StereoPosition",legacy,ini);
    stereoPosition=pos>=0 && pos<6?pos:0;
    stereoScale=GetPrivateProfileIntW(L"Radio",L"StereoScale",80,ini);
    if(stereoScale<60 || stereoScale>110)stereoScale=80;
}
static int layoutKeys(const wchar_t *ini,DWORD now,int toggle,int cycle){
    static int held;
    int cmd=toggle?1:cycle?2:0;
    if(!cmd){held=0;return 0;}
    if(held)return 0;
    held=cmd;
    if(cmd==1)InterlockedExchange(&stereoVisible,!stereoVisible);
    else InterlockedExchange(&stereoPosition,(stereoPosition+1)%6);
    if(!stereoVisible)InterlockedExchange(&screenStamp,0);
    InterlockedExchange(&stereoPreview,stereoVisible?(LONG)now:0);
    wchar_t value[4]={(wchar_t)(L'0'+(cmd==1?stereoVisible:stereoPosition)),0};
    return WritePrivateProfileStringW(L"Radio",cmd==1?L"ShowRadioScreen":L"StereoPosition",value,ini)?cmd:-cmd;
}
static HRESULT paintScreen(IDirect3DDevice9 *d,UINT w,UINT h,float offset,int alpha,int width){
    D3DVIEWPORT9 vp={0,0,w,h,0,1};IDirect3DDevice9_SetViewport(d,&vp);
    IDirect3DDevice9_SetVertexShader(d,NULL);IDirect3DDevice9_SetPixelShader(d,NULL);
    IDirect3DDevice9_SetFVF(d,D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    IDirect3DDevice9_SetStreamSourceFreq(d,0,1);
#define RADIO_STATE(k,x) IDirect3DDevice9_SetRenderState(d,D3DRS_##k,x)
    RADIO_STATE(ZENABLE,0);RADIO_STATE(ZWRITEENABLE,0);RADIO_STATE(LIGHTING,0);
    RADIO_STATE(CULLMODE,D3DCULL_NONE);RADIO_STATE(FILLMODE,D3DFILL_SOLID);RADIO_STATE(FOGENABLE,0);
    RADIO_STATE(ALPHATESTENABLE,0);RADIO_STATE(STENCILENABLE,0);RADIO_STATE(SCISSORTESTENABLE,0);
    RADIO_STATE(SRGBWRITEENABLE,0);RADIO_STATE(COLORWRITEENABLE,7);RADIO_STATE(CLIPPLANEENABLE,0);
    RADIO_STATE(ALPHABLENDENABLE,1);RADIO_STATE(BLENDOP,D3DBLENDOP_ADD);RADIO_STATE(SEPARATEALPHABLENDENABLE,0);
    RADIO_STATE(SRCBLEND,D3DBLEND_ONE);RADIO_STATE(DESTBLEND,D3DBLEND_INVSRCALPHA);
#undef RADIO_STATE
    IDirect3DDevice9_SetTexture(d,0,(IDirect3DBaseTexture9*)screenTexture);
#define RADIO_STAGE(k,x) IDirect3DDevice9_SetTextureStageState(d,0,D3DTSS_##k,x)
    RADIO_STAGE(COLOROP,D3DTOP_MODULATE);RADIO_STAGE(COLORARG1,D3DTA_TEXTURE);RADIO_STAGE(COLORARG2,D3DTA_DIFFUSE);
    RADIO_STAGE(ALPHAOP,D3DTOP_MODULATE);RADIO_STAGE(ALPHAARG1,D3DTA_TEXTURE);RADIO_STAGE(ALPHAARG2,D3DTA_DIFFUSE);
    RADIO_STAGE(TEXCOORDINDEX,0);RADIO_STAGE(TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);RADIO_STAGE(RESULTARG,D3DTA_CURRENT);
#undef RADIO_STAGE
    IDirect3DDevice9_SetTextureStageState(d,1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(d,1,D3DTSS_ALPHAOP,D3DTOP_DISABLE);
    IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_SRGBTEXTURE,0);
    IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
    IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);
    IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_MIPFILTER,D3DTEXF_NONE);
    IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP);
    IDirect3DDevice9_SetSamplerState(d,0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP);
    float x,y,s=placeStereo(w,h,&x,&y);
    HRESULT hr=panelQuad(d,x,y,1200*s,232*s,0,0,1200,232,alpha,alpha);
    int tier=display->tier;
    if(tier==LUXURY){
        LONG t=dialTime;
        if(t>=0 && t<1440 && SUCCEEDED(hr)){
            hr=dialHand(d,x,y,s,(t%720)*(6.28318530718f/720),1216,alpha);
            if(SUCCEEDED(hr))hr=dialHand(d,x,y,s,(t%60)*(6.28318530718f/60),1380,alpha);
        }
    }
    float start=tier==LUXURY?284:tier==ECONOMY?80:54;
    float span=tier==LUXURY?860:tier==ECONOMY?1040:1080;
    int still=display->stationary;
    if(still){offset=0;span=fminf(span,(float)width);}
    float edge[4]={0,18,span-18,span};
    int a[4]={still?alpha:0,alpha,alpha,still?alpha:0};
    // Split at both atlas row boundaries and the wrap point. Always draw
    // enough copies of the strip to fill the window, even on short songs.
    for(int j=0;j<3 && SUCCEEDED(hr);j++){
        float p=edge[j],stop=edge[j+1];
        while(p<stop){
            float src=fmodf(p+offset,(float)width);
            int row=(int)(src/2048);
            float u=src-row*2048;
            float count=fminf(stop-p,fminf(2048-u,width-src));
            if(row>4 || count<=0 || p+count<=p)break;
            float grad=(a[j+1]-a[j])/(stop-edge[j]);
            hr=panelQuad(d,x+(start+p)*s,y+(tier==ECONOMY?98:106)*s,count*s,96*s,u,240+100*row,count,96,
                a[j]+(int)((p-edge[j])*grad),a[j]+(int)((p+count-edge[j])*grad));
            if(FAILED(hr))break;
            p+=count;
        }
    }
    return hr;
}

static void composite(IDirect3DDevice9 *d,int inScene){
    DWORD now=GetTickCount();LONG serial=screenSerial;
    if(!stereoVisible || !display || !serial || !screenAlive || !screenStamp || now-(DWORD)screenStamp>220 ||
       display->request!=serial || display->ready!=serial || (timing && timing->blocked))return;
    MemoryBarrier();
    int width=display->width;
    if(width<8 || width>10240)return;
    float offset;int alpha=screenScroll(now-(DWORD)screenAt,width,&offset,screenVolume);
    if(!alpha)return;
    IDirect3DStateBlock9 *snapshot=NULL;
    IDirect3DSurface9 *target=NULL,*back=NULL;
    D3DSURFACE_DESC info;
    HRESULT hr=E_FAIL;
    if(FAILED(IDirect3DDevice9_GetBackBuffer(d,0,0,D3DBACKBUFFER_TYPE_MONO,&back)) ||
        FAILED(IDirect3DSurface9_GetDesc(back,&info)) ||
        FAILED(IDirect3DDevice9_GetRenderTarget(d,0,&target)))goto done;
    if(inScene && target!=back)goto done;
    if(!atlasUpload(d,serial))goto done;
    if(FAILED(IDirect3DDevice9_CreateStateBlock(d,D3DSBT_ALL,&snapshot)))goto done;
    if(!inScene && FAILED(IDirect3DDevice9_BeginScene(d)))goto done;
    if(target==back || SUCCEEDED(IDirect3DDevice9_SetRenderTarget(d,0,back))){
        hr=paintScreen(d,info.Width,info.Height,offset,alpha,width);
        if(target!=back)IDirect3DDevice9_SetRenderTarget(d,0,target);
    }
    IDirect3DStateBlock9_Apply(snapshot);
    if(!inScene)IDirect3DDevice9_EndScene(d);
done:
    if(snapshot)IDirect3DStateBlock9_Release(snapshot);
    if(target)IDirect3DSurface9_Release(target);
    if(back)IDirect3DSurface9_Release(back);
    if(SUCCEEDED(hr)){InterlockedIncrement(&screenDraws);screenReady=serial;}
    else InterlockedIncrement(&screenErrors);
}
typedef HRESULT (WINAPI *ScreenPresent)(IDirect3DDevice9*,const RECT*,const RECT*,HWND,const RGNDATA*);
typedef HRESULT (WINAPI *ScreenEnd)(IDirect3DDevice9*);
static ScreenPresent oldPresent;
static ScreenEnd oldEnd;
static volatile LONG lastPresent,screenBusy;
// CE 1.2.0.59 may publish a command-buffer wrapper instead of the D3D9
// device. Match the known wrapper and its two forwarding slots first.
static DWORD screenWrapper;
static volatile LONG screenEnds;
static int isScreenDevice(IDirect3DDevice9 *d){
    DWORD current=*(volatile DWORD*)GAME(0x17ed8d8);
    if(screenWrapper){
        if(current!=screenWrapper)return 0;
        current=*(volatile DWORD*)(uintptr_t)(current+0x11ac);
    }
    return current==(DWORD)(uintptr_t)d;
}
static HRESULT WINAPI presentStereo(IDirect3DDevice9 *d,const RECT *src,const RECT *dst,HWND wnd,const RGNDATA *dirty){
    if(isScreenDevice(d) && !InterlockedCompareExchange(&screenBusy,1,0)){
        InterlockedIncrement(&screenPresents);lastPresent=GetTickCount();
        composite(d,0);InterlockedExchange(&screenBusy,0);
    }
    return oldPresent(d,src,dst,wnd,dirty);
}
static HRESULT WINAPI endStereo(IDirect3DDevice9 *d){
    if(!isScreenDevice(d))return oldEnd(d);
    InterlockedIncrement(&screenEnds);
    if(GetTickCount()-(DWORD)lastPresent>1000 &&
        !InterlockedCompareExchange(&screenBusy,1,0)){
        composite(d,1);InterlockedExchange(&screenBusy,0);
    }
    return oldEnd(d);
}
static int dxOwner(void *entry){
    HMODULE owner=NULL;
    return entry && GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
        GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)entry,&owner) &&
        (owner==GetModuleHandleW(L"d3d9.dll") || owner==GetModuleHandleW(L"vulkan.dll")) &&
        GetProcAddress(owner,"Direct3DCreate9")!=NULL;
}
static int resolveScreen(DWORD dev,DWORD *resolved,DWORD *wrapper){
    *wrapper=0;*resolved=0;
    DWORD table=locationWord(dev);
    if(!dev || !table)return 0;
    if(dev==(DWORD)(uintptr_t)GAME(0x18dc2b8)){
        if(table!=(DWORD)(uintptr_t)GAME(0xfca26c) ||
           locationWord(table+17*4)!=(DWORD)(uintptr_t)GAME(0x4212f0) ||
           locationWord(table+42*4)!=(DWORD)(uintptr_t)GAME(0x421770))return -4;
        *wrapper=dev;
        DWORD inner=locationWord(dev+0x11ac);
        if(!inner || inner==dev)return 0;
        table=locationWord(inner);
        if(!table)return 0;
    }
    for(int i=0;i<3;i++){
        int slot=i==0?17:i==1?42:57;
        if(!dxOwner((void*)(uintptr_t)locationWord(table+slot*4)))return -2;
    }
    *resolved=table;return 1;
}
static int connectScreen(void){
    // Known CE build only. Validate the device reference used by SetRenderState.
    if(*GAME(0x6182e8)!=0xa1 || wordAt(GAME(0x6182e9))!=(DWORD)(uintptr_t)GAME(0x17ed8d8) ||
       memcmp(GAME(0x6182f7),"\xff\x91\xe4\x00\x00\x00",6))return -1;
    DWORD dev=locationWord((uintptr_t)GAME(0x17ed8d8)),table=0,wrapper=0;
    int result=resolveScreen(dev,&table,&wrapper);
    if(result!=1)return result;
    screenWrapper=wrapper;
    void *present=(void*)(uintptr_t)locationWord(table+17*4);
    void *end=(void*)(uintptr_t)locationWord(table+42*4);
    if(!dxOwner(present) || !dxOwner(end) || !dxOwner((void*)(uintptr_t)locationWord(table+57*4)))return -2;
    int mask=0;
    if(MH_CreateHook(present,presentStereo,(LPVOID*)&oldPresent)==MH_OK &&
        MH_QueueEnableHook(present)==MH_OK)mask|=1;
    if(MH_CreateHook(end,endStereo,(LPVOID*)&oldEnd)==MH_OK &&
        MH_QueueEnableHook(end)==MH_OK)mask|=2;
    if(!mask || MH_ApplyQueued()!=MH_OK)return -3;
    return mask;
}
