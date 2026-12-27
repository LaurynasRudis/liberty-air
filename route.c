#include "input.h"
#include <roapi.h>
#include <winstring.h>
#define WINRT(name) ((__typeof__(&name))GetProcAddress(GetModuleHandleW(L"combase.dll"),#name))
#define WindowsCreateString WINRT(WindowsCreateString)
#define WindowsDeleteString WINRT(WindowsDeleteString)
#define WindowsGetStringRawBuffer WINRT(WindowsGetStringRawBuffer)
#define RoGetActivationFactory WINRT(RoGetActivationFactory)
#include <tlhelp32.h>
static void **policy;
#include "cable.h"
#include "players.h"
static wchar_t endpoint[256];
static wchar_t route[512];
static HSTRING str(const wchar_t *s){HSTRING h=NULL;if(*s)WindowsCreateString(s,wcslen(s),&h);return h;}
static HRESULT get(DWORD pid,int role,wchar_t *buf){
 HSTRING h=NULL;
 HRESULT hr=((HRESULT(WINAPI*)(void*,DWORD,int,int,HSTRING*))(*(void***)policy)[26])(policy,pid,0,role,&h);
 if(hr==HRESULT_FROM_WIN32(ERROR_NOT_FOUND))hr=S_OK;
 buf[0]=0;
 if(SUCCEEDED(hr)&&h){
  UINT32 n;const wchar_t *s=WindowsGetStringRawBuffer(h,&n);
  if(n<512)wcscpy(buf,s);else hr=E_FAIL;
 }
 WindowsDeleteString(h);return hr;
}
static HRESULT put(DWORD pid,int role,const wchar_t *s){
 HSTRING h=str(s);if(*s&&!h)return E_FAIL;
 HRESULT hr=((HRESULT(WINAPI*)(void*,DWORD,int,int,HSTRING))(*(void***)policy)[25])(policy,pid,0,role,h);
 WindowsDeleteString(h);return hr;
}
// Permit a known active sink only when both playback defaults are safe.
// Recheck the same endpoint while running, even if a different device appears.
static int unsafeDefault;
static int available(void){
 unsafeDefault=0;
 IMMDeviceEnumerator *de=NULL; IMMDeviceCollection *all=NULL;UINT n=0;
 if(FAILED(CoCreateInstance(&CLSID_MMDeviceEnumerator,NULL,CLSCTX_ALL,&IID_IMMDeviceEnumerator,(void**)&de)))return 0;
 int found=0,safe=1;
 for(int role=0;role<3;role++){
    IMMDevice *d=NULL;
    if(FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(de,eRender,role,&d)))safe=0;
    else{
        LPWSTR id=NULL;
        if(FAILED(IMMDevice_GetId(d,&id))||chosenSink(d,id))safe=0;
        CoTaskMemFree(id);IMMDevice_Release(d);
    }
 }
 if(SUCCEEDED(IMMDeviceEnumerator_EnumAudioEndpoints(de,eRender,DEVICE_STATE_ACTIVE,&all))){
    IMMDeviceCollection_GetCount(all,&n);
    for(UINT j=0;j<n&&!found;j++){
        IMMDevice *dev=NULL;LPWSTR value=NULL;
        if(SUCCEEDED(IMMDeviceCollection_Item(all,j,&dev))){
            if(SUCCEEDED(IMMDevice_GetId(dev,&value))&&chosenSink(dev,value)&&wcslen(value)<256&&
               (!*endpoint||!_wcsicmp(endpoint,value))){
                wcscpy(endpoint,value);found=1;
            }
            CoTaskMemFree(value);IMMDevice_Release(dev);
        }
    }
    IMMDeviceCollection_Release(all);
 }
 IMMDeviceEnumerator_Release(de);
 unsafeDefault=!safe;return safe&&found;
}
static int routed(DWORD pid){
 wchar_t value[512];
 if(!pid)return 0;
 for(int j=0;j<2;j++)if(FAILED(get(pid,j,value))||_wcsicmp(route,value))return 0;
 return 1;
}
static volatile LONG *view;
static HANDLE game;
static int closing(void){return view&&(view[131]||WaitForSingleObject(game,0)!=WAIT_TIMEOUT);}
static void status(int n){if(view)view[132]=n;}
static int restore(int j,DWORD pid,const wchar_t *old){
 wchar_t now[512];
 if(!playerProcess(pid)||FAILED(get(pid,j,now)))return 0;
 // Preserve explicit user changes made in Windows during the game.
 if(_wcsicmp(route,now))return 1;
 return SUCCEEDED(put(pid,j,old)) && SUCCEEDED(get(pid,j,now)) && !_wcsicmp(now,old);
}
static int finish(int code){
 if(view){view[18]=0;view[133]=1;UnmapViewOfFile((void*)view);view=NULL;}
 return code;
}
int main(int argc,char **argv){
 if(argc<2||argc>3)return 3;
 if(argc==3){
  activePlayer=parsePlayer(argv[2]);
  if(activePlayer<0)return 3;
 }
 int check=!strcmp(argv[1],"--check"),verify=!strcmp(argv[1],"--verify"),test=!strcmp(argv[1],"--test");
 if(!test&&!check&&!verify){
  DWORD id=strtoul(argv[1],NULL,10);
  game=OpenProcess(SYNCHRONIZE,FALSE,id);
  if(!game)return 4;
  wchar_t name[80];swprintf(name,80,L"Local\\LibertyAir22_%lu",id);
  HANDLE map=OpenFileMappingW(FILE_MAP_WRITE,FALSE,name);
  view=map?MapViewOfFile(map,FILE_MAP_WRITE,0,0,4096):NULL;
  if(map)CloseHandle(map);
  if(!view)return 4;
 }
 wchar_t ini[MAX_PATH]={0};DWORD len=GetModuleFileNameW(NULL,ini,MAX_PATH);
 if(!len||len>MAX_PATH-24||!wcsrchr(ini,L'\\'))return 4;
 wcscpy(wcsrchr(ini,L'\\')+1,L"LibertyAir2.ini");
 loadSink(ini);
 if(activePlayer==CUSTOM_PLAYER && !loadCustomPlayer(ini))return finish(13);
 CoInitializeEx(NULL,COINIT_MULTITHREADED);
 GUID iid={0xab3d4648,0xe242,0x459f,{0xb0,0x2f,0x54,0x1c,0x70,0x30,0x63,0x24}};
 HSTRING cls=str(L"Windows.Media.Internal.AudioPolicyConfig");
 HRESULT hr=RoGetActivationFactory(cls,&iid,(void**)&policy);WindowsDeleteString(cls);
 if(FAILED(hr)){status(ROUTE_ERROR);return finish(2);}
 if(!available()){
   int reason=unsafeDefault?ROUTE_DEFAULT:ROUTE_MISSING;
   status(reason);return finish(reason==ROUTE_DEFAULT?12:11);
 }
 swprintf(route,512,L"\\\\?\\SWD#MMDEVAPI#%ls#{e6327cad-dcec-4949-ae8a-991e976a79d2}",endpoint);
 if(check){wprintf(L"Silent output ready, %ls pid=%lu\n",players[activePlayer].label,selectedProcess());return 0;}
 if(verify)return routed(selectedProcess())?0:10;
 // A closed player can still have a helper waiting to restore its route.
 // A different custom player must not wait on that helper's lock.
 wchar_t mutexName[80];swprintf(mutexName,80,L"Local\\LibertyAir4Route_%d",activePlayer);
 if(activePlayer==CUSTOM_PLAYER){
    wchar_t key[MAX_PATH];wcscpy(key,customFile);CharLowerBuffW(key,(DWORD)wcslen(key));
    DWORD id=2166136261u;
    for(const wchar_t *p=key;*p;p++)id=(id^*p)*16777619u;
    swprintf(mutexName,80,L"Local\\LibertyAir4Route_Custom_%08lx",id);
 }
 HANDLE lock=CreateMutexW(NULL,FALSE,mutexName);
 if(!lock)return finish(5);
 status(ROUTE_READY);
 DWORD wait;
 while((wait=WaitForSingleObject(lock,250))==WAIT_TIMEOUT)
  if(test||closing())return finish(5);
 if(wait!=WAIT_OBJECT_0&&wait!=WAIT_ABANDONED)return finish(5);
 DWORD pid=0;wchar_t old[2][512]={0},now[512]={0};
 status(ROUTE_WAIT);
 DWORD checked=GetTickCount();
 while(!(pid=selectedProcess())){
    if(test||closing())return finish(6);
    if(GetTickCount()-checked>=(sinkMode?850:3000)){
        if(!available())return finish(unsafeDefault?12:11);
        checked=GetTickCount();
    }
    Sleep(250);
 }
 if(closing())return finish(0);
 if(!available())return finish(unsafeDefault?12:11);
 for(int j=0;j<2;j++)if(FAILED(get(pid,j,old[j]))){status(ROUTE_ERROR);return finish(7);}
 int ok=1,changed[2]={0};
 for(int j=0;j<2;j++){
  if(!playerProcess(pid)||closing()){ok=0;break;}
  if(!_wcsicmp(old[j],route))continue;
  hr=put(pid,j,route);
  if(SUCCEEDED(hr))changed[j]=1;
  if(FAILED(hr)||FAILED(get(pid,j,now))||_wcsicmp(route,now)){ok=0;break;}
 }
 if(!ok)status(ROUTE_ERROR);
 else if(test){Sleep(700);ok=routed(pid);}
 else{
   while(!closing()){
     if(GetTickCount()-checked>=(sinkMode?850:3000)){
        if(!available()){
            status(unsafeDefault?ROUTE_DEFAULT:ROUTE_MISSING);
            // Give the selected player's media session a chance to pause before
            // restoring its prior route. Windows may already have rerouted it.
            if(view[18] && view[24] && GetTickCount()-(DWORD)view[24]<1500){
                view[18]=0;view[134]=(LONG)GetTickCount();
                for(int spin=0;spin<25 && view[134] && !closing();spin++)Sleep(40);
                view[134]=0;
            }
            ok=0;break;
        }
        checked=GetTickCount();
     }
     if(!playerProcess(pid))pid=selectedProcess();
     int valid=pid&&routed(pid);
     view[18]=valid?(LONG)GetTickCount():0;
     status(valid?ROUTE_ON:pid?ROUTE_ERROR:ROUTE_WAIT);
     WaitForSingleObject(game,300);
   }
   if(closing() && view[22] && view[18] && view[24] && GetTickCount()-(DWORD)view[24]<4500)
     for(int k=0;k<120&&!view[21];k++)Sleep(40);
 }
 if(view)view[18]=0;
 for(int attempt=0;attempt<30;attempt++){
   if(!changed[0]&&!changed[1])break;
   while(!playerProcess(pid)&&!(pid=selectedProcess())){
      // Windows requires a live PID to restore persisted per-app preferences.
      // Detach from the game map so a different player can start immediately.
      if(view)finish(0);
      Sleep(750);
   }
   for(int j=0;j<2;j++)if(changed[j]&&restore(j,pid,old[j]))changed[j]=0;
   if(changed[0]||changed[1])Sleep(300);
 }
 if(changed[0]||changed[1]){status(ROUTE_ERROR);return finish(9);}
 puts("Previous app routing restored");return finish(ok?0:8);
}
