#pragma once
enum { AWAY=1, MENU=2, PAUSE=4, CINEMA=8, LOADING=16 };
static int gameFlags(int focused,int menu,int pause,int scene,int player,DWORD stalled){
    return (!focused?AWAY:0)|(menu?MENU:0)|(pause?PAUSE:0)|(scene?CINEMA:0)|
        ((!player||stalled>=1250)?LOADING:0);
}
static int gameReason(DWORD now,int focused){
    uintptr_t base=(uintptr_t)GetModuleHandleW(NULL)-0x400000;
    static DWORD stamp,lastMove;
    DWORD id=32,info=0,ped=0,scene=0,clock=0;
    BYTE menu=0;WORD paused=0;
    readRadio(base+0x11609f6,&menu,1);
    readRadio(base+0x1173590,&paused,2);
    readRadio(base+0x129475c,&scene,4);
    readRadio(base+0x11735b4,&clock,4);
    if(!lastMove || stamp!=clock){stamp=clock;lastMove=now;}
    if(readRadio(base+0x1036f14,&id,4)&&id<32 &&
       readRadio(base+0x11a8808+4*id,&info,4)&&info)
        readRadio((uintptr_t)info+0x598,&ped,4);
    return gameFlags(focused,menu,paused,scene,ped!=0,now-lastMove);
}
static int stableReason(int flags,DWORD now){
    static int held;
    static DWORD clearAt;
    if(flags){held=flags;clearAt=now;}
    else if(now-clearAt>=450)held=0;
    return held;
}
