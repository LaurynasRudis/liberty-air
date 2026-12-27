#pragma once
#define COBJMACROS
#define INITGUID
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <audioclient.h>
#include <stdio.h>
#include <stdint.h>
#include <math.h>
// Win32 AUDIOCLIENT_ACTIVATION_PARAMS layout (missing in the MinGW 0.13 headers).
typedef struct { DWORD type, pid, mode; } ProcessParams;
typedef struct { IActivateAudioInterfaceCompletionHandler iface; LONG refs; HANDLE ready; HRESULT hr; IAudioClient *client; } Completion;
static ULONG WINAPI retain(IActivateAudioInterfaceCompletionHandler *h){return InterlockedIncrement(&((Completion*)h)->refs);}
static ULONG WINAPI drop(IActivateAudioInterfaceCompletionHandler *h){
    Completion *c=(Completion*)h; LONG r=InterlockedDecrement(&c->refs);
    if(!r){if(c->client)IAudioClient_Release(c->client);CloseHandle(c->ready);free(c);}
    return r;
}
static HRESULT WINAPI query(IActivateAudioInterfaceCompletionHandler *h,REFIID iid,void **out){
    *out=NULL;
    if(!IsEqualIID(iid,&IID_IUnknown) && !IsEqualIID(iid,&IID_IAgileObject) &&
       !IsEqualIID(iid,&IID_IActivateAudioInterfaceCompletionHandler))return E_NOINTERFACE;
    *out=h;retain(h);return S_OK;
}
static HRESULT WINAPI completed(IActivateAudioInterfaceCompletionHandler *h,IActivateAudioInterfaceAsyncOperation *op){
    Completion *c=(Completion*)h; IUnknown *obj=NULL;HRESULT result=E_FAIL;
    c->hr=IActivateAudioInterfaceAsyncOperation_GetActivateResult(op,&result,&obj);
    if(SUCCEEDED(c->hr))c->hr=result;
    if(SUCCEEDED(c->hr) && obj)c->hr=IUnknown_QueryInterface(obj,&IID_IAudioClient,(void**)&c->client);
    if(obj)IUnknown_Release(obj);
    SetEvent(c->ready);return S_OK;
}
static IActivateAudioInterfaceCompletionHandlerVtbl table={query,retain,drop,completed};
typedef struct { IAudioClient *client;IAudioCaptureClient *read; } Input;
static void stopInput(Input *i){
    if(i->client)IAudioClient_Stop(i->client);
    if(i->read)IAudioCaptureClient_Release(i->read);
    if(i->client)IAudioClient_Release(i->client);
    *i=(Input){0};
}
static HRESULT startInput(Input *i,DWORD pid){
    if(!pid)return E_INVALIDARG;
    Completion *c=calloc(1,sizeof *c);if(!c)return E_OUTOFMEMORY;
    c->iface.lpVtbl=&table;c->refs=1;c->ready=CreateEventW(NULL,TRUE,FALSE,NULL);
    ProcessParams params={1,pid,0};
    PROPVARIANT v={0};v.vt=VT_BLOB;v.blob.cbSize=sizeof params;v.blob.pBlobData=(BYTE*)&params;
    IActivateAudioInterfaceAsyncOperation *op=NULL;
    HRESULT hr=ActivateAudioInterfaceAsync(L"VAD\\Process_Loopback",&IID_IAudioClient,&v,&c->iface,&op);
    if(SUCCEEDED(hr)){
        hr=WaitForSingleObject(c->ready,4000)==WAIT_OBJECT_0?c->hr:E_FAIL;
        IActivateAudioInterfaceAsyncOperation_Release(op);
    }
    if(SUCCEEDED(hr)&&c->client){i->client=c->client;c->client=NULL;}
    drop(&c->iface);
    if(!i->client)return FAILED(hr)?hr:E_FAIL;
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,44100,176400,4,16,0};
    hr=IAudioClient_Initialize(i->client,AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK|
         AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,1000000,0,&fmt,NULL);
    if(SUCCEEDED(hr))hr=IAudioClient_GetService(i->client,&IID_IAudioCaptureClient,(void**)&i->read);
    if(SUCCEEDED(hr))hr=IAudioClient_Start(i->client);
    if(FAILED(hr))stopInput(i);
    return hr;
}
