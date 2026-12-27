#pragma once
// A fixed-size character window like late-2000s scrolling RadioText.
// The native text fallback loops at a whole-character cadence.
enum { RDS_CELLS=24 };
static volatile LONG rdsMode=1;
static volatile LONG rdsSpeed=215;
static DWORD rdsWindow(wchar_t *out,const wchar_t *title,const wchar_t *artist,DWORD age){
    wchar_t tape[200];unsigned n=0;
    for(int j=0;j<2;j++){
        const wchar_t *part=j?title:artist;
        if(!*part)continue;
        if(n){tape[n++]=' ';tape[n++]='-';tape[n++]=' ';}
        for(unsigned i=0;i<95 && part[i];i++){
            wchar_t c=part[i];
            if(c>='a' && c<='z')c-=32;
            tape[n++]=(c=='~'||c=='%'||c<32)?' ':c;
        }
    }
    DWORD step=(DWORD)rdsSpeed;
    if(!n){out[0]=0;return hudMs;}
    tape[n++]=' ';tape[n++]='*';tape[n++]=' ';
    DWORD length=n*step+500;
    if(length<(DWORD)hudMs)length=hudMs;
    for(unsigned i=0;i<RDS_CELLS;i++)out[i]=tape[(age/step+i)%n];
    out[RDS_CELLS]=0;
    return length;
}
