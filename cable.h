#pragma once
#include <propsys.h>
static int sinkName(const wchar_t *name){return name && (!_wcsicmp(name,L"CABLE Input (VB-Audio Virtual Cable)") || !_wcsicmp(name,L"Speakers (Liberty Air Silent Output)") || !_wcsicmp(name,L"Liberty Air Silent Output"));}
static int isCable(IMMDevice *d){
 static const PROPERTYKEY name={{0xa45c254e,0xdf1c,0x4efd,{0x80,0x20,0x67,0xd1,0x46,0xa8,0x50,0xe0}},14};
 IPropertyStore *p=NULL;PROPVARIANT v={0};
 int ok=SUCCEEDED(IMMDevice_OpenPropertyStore(d,STGM_READ,&p))&&SUCCEEDED(IPropertyStore_GetValue(p,&name,&v))&&v.vt==VT_LPWSTR
 &&sinkName(v.pwszVal);
 PropVariantClear(&v);if(p)IPropertyStore_Release(p);return ok;
}

// Pin an explicitly approved Windows endpoint. If an ID is invalid or missing,
// a manual configuration must never silently select another audio device.
static wchar_t sinkId[256];
static int sinkMode;
static void loadSink(const wchar_t *ini){
 sinkMode=GetPrivateProfileIntW(L"Radio",L"OutputMode",0,ini);
 GetPrivateProfileStringW(L"Radio",L"OutputDeviceId",L"",sinkId,256,ini);
}
static int chosenSink(IMMDevice *d,const wchar_t *id){
 if(!id||!*id)return 0;
 if(sinkMode==1)return *sinkId && !_wcsicmp(id,sinkId);
 if(sinkMode!=0 || (*sinkId && _wcsicmp(id,sinkId)))return 0;
 return isCable(d);
}
