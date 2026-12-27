using System;
using System.Diagnostics;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Threading;
using Windows.Media.Control;
using Manager=Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager;
using Session=Windows.Media.Control.GlobalSystemMediaTransportControlsSession;
using Status=Windows.Media.Control.GlobalSystemMediaTransportControlsSessionPlaybackStatus;
[assembly:System.Reflection.AssemblyTitle("Liberty Air Clock")]
class Clock {
 static T Wait<T>(Windows.Foundation.IAsyncOperation<T> op){
  for(int j=0;j<200 && op.Status==Windows.Foundation.AsyncStatus.Started;j++)Thread.Sleep(10);
  return op.GetResults();
 }
 static int player;
 static readonly string[][] sessionIds={
   new[]{"SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify","Spotify.exe","Spotify"},
   new[]{"Microsoft.ZuneMusic_8wekyb3d8bbwe!Microsoft.ZuneMusic","Microsoft.Media.Player.exe"},
   new[]{"AppleInc.AppleMusicWin_nzyj5cx40ttqa!App","AppleMusic.exe"},
   new[]{"vlc.exe","org.videolan.vlc","VideoLAN.VLC"},
   new[]{"wmplayer.exe","Microsoft.WindowsMediaPlayer"},
   new[]{"foobar2000.exe","foobar2000"},
   new[]{"MusicBee.exe","MusicBee"},
   new[]{"AIMP.exe","AIMP"},new[]{"CustomTest.exe"},
   new[]{"Amazon Music.exe","Amazon Music","AmazonMusic"},
   new[]{"TIDAL.exe","TIDAL","com.squirrel.TIDAL.TIDAL"}
 };
 static bool Matches(string id){
  if(String.IsNullOrEmpty(id))return false;
  if(player==CustomPlayer.Id){
   string path=sessionIds[player][0];
   return String.Equals(id,path,StringComparison.OrdinalIgnoreCase)||
          (id.IndexOfAny(new[]{'\\','/'})<0 && String.Equals(id,Path.GetFileName(path),StringComparison.OrdinalIgnoreCase));
  }
  foreach(string known in sessionIds[player])
   if(String.Equals(id,known,StringComparison.OrdinalIgnoreCase)||
      (known.EndsWith(".exe")&&id.EndsWith("\\"+known,StringComparison.OrdinalIgnoreCase)))return true;
  return false;
 }
 static Session Find(Manager manager){
  Session result=null;
  foreach(Session s in manager.GetSessions()){
   if(!Matches(s.SourceAppUserModelId))continue;
   if(result!=null)return null;
   result=s;
  }
  return result;
 }
 // Only our confirmed radio break may take ownership of a pause.
 static bool CanRestart(int id,int seen,int elapsed,int expected,int len,int pos,Status state){
  return id>0 && id!=seen && elapsed>=0 && elapsed<1000 && expected==len &&
         pos>1000 && len-pos>6000 && state==Status.Playing;
 }
 static bool MayPause(bool request,bool tried,Status state,int pos,int len){
  return request && !tried && state==Status.Playing && pos>=6000 && pos<24000 && len>pos+5000;
 }
 static bool Retry(bool request,Status state,int elapsed,int attempts,int since){
  return (!request || elapsed>145000) && state==Status.Paused && attempts<5 && since>=1400;
 }
 static int Live(Status state,double age){
  return state==Status.Playing && age<10000 && age>=-1000 ? 1:0;
 }
 static bool Fresh(int now,int at,int limit){
  int age=unchecked(now-at);return at!=0 && age>=0 && age<=limit;
 }
 // Once Spotify plays, any later pause belongs to the user or the break controller.
 static int FirstTune(int now,int tune,int route,Status state,bool canPlay,ref bool consumed){
  if(consumed)return 0;
  if(state==Status.Playing){consumed=true;return 2;}
  if(!Fresh(now,tune,300))return 0;
  if(!Fresh(now,route,750)||!canPlay||
     (state!=Status.Paused && state!=Status.Stopped))return 3;
  consumed=true;return 1;
 }
 // The radio break and the game can independently require silence.
 enum GameOp { None, Pause, Resume, Forget }
 static GameOp Decide(bool blocked,bool route,bool owned,bool breakOwned,bool same,Status state){
  if(owned && !same)return GameOp.Forget;
  if(blocked)return route && state==Status.Playing && !breakOwned?GameOp.Pause:GameOp.None;
  if(!owned)return GameOp.None;
  if(state==Status.Playing || breakOwned)return GameOp.Forget;
  return route && state==Status.Paused?GameOp.Resume:GameOp.None;
 }
 // The media status can lag both commands. Send explicit Play once on
 // return, then require new Spotify audio before relinquishing ownership.
 class MenuPause {
  int changed;
  public void Reset(){changed=0;}
  public GameOp Poll(int now,bool blocked,bool route,bool owned,bool other,int song,int saved,
                     int len,int pos,Status state,int tries,int sent,int audio){
   if(!owned || other){Reset();return Decide(blocked,route,owned,other,true,state);}
   if(len<=0 || song<=0)return GameOp.None;
   int elapsed=unchecked(now-sent);
   bool heard=Fresh(now,audio,350) && unchecked(audio-sent)>=180;
   if(len!=song || (tries==0 && state==Status.Paused && Math.Abs((long)saved-pos)>4500)){
    if(changed==0)changed=now;
    return unchecked(now-changed)>=1200?GameOp.Forget:GameOp.None;
   }
   changed=0;
   if(!route)return GameOp.None;
   if(blocked)return state==Status.Playing && heard && elapsed>1500?GameOp.Pause:GameOp.None;
   if(tries>0 && heard)return GameOp.Forget;
   if(state!=Status.Paused && state!=Status.Playing)return GameOp.None;
   return GameOp.Resume;
  }
 }
 static bool MenuTest(){
  var menu=new MenuPause();
  return menu.Poll(8000,false,true,true,false,225241,27183,225241,34183,Status.Playing,0,1000,995)==GameOp.Resume &&
   menu.Poll(8200,false,true,true,false,225241,27183,225241,27183,Status.Paused,1,8000,7990)==GameOp.Resume &&
   menu.Poll(8300,false,true,true,false,225241,27183,225241,27183,Status.Paused,1,8000,8290)==GameOp.Forget &&
   menu.Poll(8600,false,true,false,false,225241,27183,225241,27183,Status.Paused,0,8000,8290)==GameOp.None &&
   menu.Poll(8700,true,true,true,false,225241,27183,225241,27183,Status.Playing,0,8000,8690)==GameOp.None &&
   menu.Poll(9000,false,false,true,false,225241,27183,225241,27183,Status.Paused,0,8000,8690)==GameOp.None &&
   menu.Poll(9300,false,true,true,false,225241,27183,0,0,Status.Paused,0,8000,8690)==GameOp.None &&
   menu.Poll(9400,false,true,true,false,225241,27183,240000,0,Status.Paused,0,8000,8690)==GameOp.None &&
   menu.Poll(10700,false,true,true,false,225241,27183,240000,0,Status.Paused,0,8000,8690)==GameOp.Forget;
 }
 static string Clean(string text){
  if(String.IsNullOrEmpty(text))return "";
  var line=new System.Text.StringBuilder();
  foreach(char c in text){
   if(line.Length>=90)break;
   if(!Char.IsSurrogate(c))line.Append(Char.IsControl(c)||c=='~'||c=='%'?' ':c);
  }
  return line.ToString().Trim();
 }
 static bool Allowed(int now,int at,int routed,bool blocked,bool held){
  return !blocked && !held && Fresh(now,at,900) && Fresh(now,routed,1300);
 }
 static bool Control(Session s,int cmd){
  var c=s.GetPlaybackInfo().Controls;
  if(cmd==1 && c.IsPreviousEnabled)return Wait(s.TrySkipPreviousAsync());
  if(cmd==2 && c.IsNextEnabled)return Wait(s.TrySkipNextAsync());
  if(cmd==3 && c.IsPlayPauseToggleEnabled)return Wait(s.TryTogglePlayPauseAsync());
  return false;
 }
 static bool ExitPause(Manager m,MemoryMappedViewAccessor view){
  if(view.ReadInt32(88)!=1 || !Fresh(Environment.TickCount,view.ReadInt32(72),2200))return false;
  Session s=Find(m);
  if(s==null || s.GetPlaybackInfo().PlaybackStatus!=Status.Playing)return false;
  if(!Wait(s.TryPauseAsync()))return false;
  for(int j=0;j<12;j++){
   Thread.Sleep(75);
   if(s.GetPlaybackInfo().PlaybackStatus!=Status.Playing)return true;
  }
  return false;
 }
 static bool GameTest(){
  return Decide(true,true,false,false,true,Status.Playing)==GameOp.Pause &&
   Decide(true,true,true,false,true,Status.Paused)==GameOp.None &&
   Decide(false,true,true,false,true,Status.Paused)==GameOp.Resume &&
   Decide(false,true,false,false,true,Status.Paused)==GameOp.None &&
   Decide(true,true,false,false,true,Status.Paused)==GameOp.None &&
   Decide(false,true,true,false,false,Status.Paused)==GameOp.Forget &&
   Decide(false,true,true,true,true,Status.Paused)==GameOp.Forget &&
   Decide(false,false,true,false,true,Status.Paused)==GameOp.None &&
   Decide(true,false,false,false,true,Status.Playing)==GameOp.None;
 }
 static void PublishTrack(MemoryMappedViewAccessor view,ref int version,string title,string artist){
  view.Write(128,++version);
  var bytes=System.Text.Encoding.Unicode.GetBytes(title+"\0");
  view.WriteArray(140,bytes,0,bytes.Length);
  bytes=System.Text.Encoding.Unicode.GetBytes(artist+"\0");
  view.WriteArray(332,bytes,0,bytes.Length);
  view.Write(128,++version);
 }
 static int Main(string[] args){
  try{return Run(args);}
  catch(Exception e){
   try{Console.Error.WriteLine("Liberty Air clock unavailable (0x{0:X8})",e.HResult);}catch{}
   return 20;
  }
 }
 static int Run(string[] args){
  if(args.Length==2 && args[0]=="--pick")return PlayerPicker.Run(args[1]);
  if(args.Length>1 && (!Int32.TryParse(args[1],out player)||player<0||player>=sessionIds.Length))return 21;
  if(player==CustomPlayer.Id){
   string exe=CustomPlayer.Read(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"LibertyAir2.ini"));
   if(exe=="")return 23;
   sessionIds[player][0]=exe;
  }
  if(args.Length==1 && args[0]=="--test-unavailable")throw new InvalidOperationException();
  if(args.Length==1 && args[0]=="--test"){
   if(Clean("   artist~n~%")!="artist n" || Allowed(5000,3500,4999,false,false) ||
      Allowed(5000,4800,4999,true,false) || !Allowed(5000,4800,4999,false,false))return 9;
   Console.WriteLine("PASS metadata sanitization, stale command and menu guards");
   for(int i=0;i<sessionIds.Length;i++){
    player=i;
    for(int j=0;j<sessionIds.Length;j++)if(Matches(sessionIds[j][0])!=(i==j))return 22;
    if(Matches("SpotifyHelper.exe")||Matches("GTAIV.exe"))return 22;
   }
   player=CustomPlayer.Id;sessionIds[player][0]=@"C:\Player\CustomTest.exe";
   if(!Matches("CustomTest.exe")||!Matches(sessionIds[player][0])||Matches(@"D:\Other\CustomTest.exe"))return 22;
   using(var sample=MemoryMappedFile.CreateNew(null,4096))
   using(var data=sample.CreateViewAccessor()){
      int sequence=0;
      PublishTrack(data,ref sequence,"Song","Artist");
      if(data.ReadInt16(140)!='S'||data.ReadInt16(332)!='A')return 24;
      PublishTrack(data,ref sequence,"","");
      if(data.ReadInt16(140)!=0||data.ReadInt16(332)!=0||data.ReadInt32(128)!=4)return 24;
   }
   player=0;Console.WriteLine("PASS player identity isolation and stale title removal");
   if(!GameTest() || !MenuTest())return 7;
   Console.WriteLine("PASS stale Playing, delayed Paused, fresh PCM confirmation, lost route and manual pause");
   Console.WriteLine("PASS pause ownership, user pause, station break, route loss and changed track");
   bool done=false;
   if(FirstTune(3000,0,2900,Status.Paused,true,ref done)!=0 ||
      FirstTune(3000,2999,1000,Status.Paused,true,ref done)!=3 ||
      FirstTune(3000,2999,2900,Status.Paused,false,ref done)!=3 ||
      FirstTune(3000,2999,2900,Status.Paused,true,ref done)!=1 ||
      FirstTune(9000,8999,8900,Status.Paused,true,ref done)!=0)return 5;
   done=false;
   if(FirstTune(3000,0,0,Status.Playing,false,ref done)!=2 ||
      FirstTune(9000,8999,8900,Status.Paused,true,ref done)!=0)return 6;
   Console.WriteLine("PASS first tune only, route guard, already playing, manual pause and retune");
   if(!CanRestart(4,3,200,190000,190000,55000,Status.Playing) ||
      CanRestart(4,4,200,190000,190000,55000,Status.Playing) ||
      CanRestart(4,3,200,190000,200000,55000,Status.Playing) ||
      CanRestart(4,3,200,190000,190000,55000,Status.Paused))return 1;
   if(Live(Status.Playing,200)!=1||Live(Status.Paused,100)!=0||Live(Status.Playing,11000)!=0)return 1;
   if(MayPause(true,false,Status.Playing,5999,190000) || !MayPause(true,false,Status.Playing,6000,190000) ||
      MayPause(false,false,Status.Playing,12000,190000) || MayPause(true,false,Status.Paused,12000,190000) ||
      !MayPause(true,false,Status.Playing,12000,190000) || MayPause(true,true,Status.Playing,12000,190000) ||
      Retry(true,Status.Paused,12000,0,5000) || !Retry(false,Status.Paused,12000,0,5000) ||
      !Retry(false,Status.Paused,14000,1,1600) || Retry(false,Status.Playing,14000,1,1600))return 1;
   Console.WriteLine("PASS seek-once, song change, confirmed break ownership, retry, manual pause and stale clock");return 0;
  }
  bool test=args.Length==0 || args[0]=="--metadata";
  Process host=test?null:Process.GetProcessById(int.Parse(args[0]));
  using(var map=test?null:MemoryMappedFile.OpenExisting("Local\\LibertyAir22_"+args[0]))
  using(var view=test?null:map.CreateViewAccessor()){
   Manager manager=null;
   while(test || (!host.HasExited && view.ReadInt32(524)==0)){
    try{manager=Wait(Manager.RequestAsync());if(manager!=null)break;}
    catch(Exception e){
     if(test)throw;
     view.Write(104,e.HResult);
    }
    if(test)return 20;
    if(host.WaitForExit(2000))break;
   }
   if(manager==null){view.Write(84,1);return 20;}
   if(!test)view.Write(104,0);
   int lastMeta=0,version=test?0:(view.ReadInt32(128)&~1);
   string title="",artist="";
   Windows.Foundation.IAsyncOperation<GlobalSystemMediaTransportControlsSessionMediaProperties> pending=null;
   var menu=new MenuPause();
   bool gameOwned=false;
   int returning=0;
   int gameSong=0,gamePos=0,gameTry=0,gameTries=0,noSession=0;
   bool ours=false,tried=false,consumed=false;
   int seenSeek=0,song=0,start=0,last=0,attempts=0,playingSince=0;
   while(test||(!host.HasExited && view.ReadInt32(524)==0)){
    try{
     if(!test)view.Write(96,Environment.TickCount);
     Session s=Find(manager);
     if(!test && Fresh(Environment.TickCount,view.ReadInt32(536),1100)){
      try{
       if(s!=null && s.GetPlaybackInfo().PlaybackStatus==Status.Playing &&
          s.GetPlaybackInfo().Controls.IsPauseEnabled)Wait(s.TryPauseAsync());
      }finally{view.Write(536,0);}
      continue;
     }
     if(s==null){
      if(test)return 2;
      ++noSession;
      if(player==CustomPlayer.Id && noSession==5){
       pending=null;lastMeta=0;title=artist="";
       PublishTrack(view,ref version,title,artist);
      }
      if(noSession>40 && gameOwned){gameOwned=false;view.Write(92,0);view.Write(100,-5);}
      view.Write(12,ours||gameOwned?2:0);view.Write(0,Environment.TickCount);Thread.Sleep(300);continue;
     }
     var t=s.GetTimelineProperties();
     var state=s.GetPlaybackInfo().PlaybackStatus;
     int pos=(int)t.Position.TotalMilliseconds,len=(int)t.EndTime.TotalMilliseconds;
     double age=(DateTimeOffset.UtcNow-t.LastUpdatedTime).TotalMilliseconds;
     if(state==Status.Playing && age>0 && age<3600000 && (age<10000 || player!=0)){
      pos+=(int)age;
      if(player!=0 && pos<=len)age=0;
     }
     int now=Environment.TickCount;
     if(test && args.Length>0){
      var info=Wait(s.TryGetMediaPropertiesAsync());
      Console.WriteLine("Read-only player metadata: title={0}, artist={1}",Clean(info.Title).Length>0,Clean(info.Artist).Length>0);
      return 0;
     }
     if(test){Console.WriteLine("{0} position={1} length={2} age={3}",state,pos,len,age);return 0;}
     noSession=0;
     bool blocked=view.ReadInt32(80)!=0;
     bool routed=Fresh(now,view.ReadInt32(72),1300);

     int cmd=view.ReadInt32(116);
     if(cmd!=0){
      int at=view.ReadInt32(120);view.Write(116,0);
      bool ok=false;
      try{
       if(Allowed(now,at,view.ReadInt32(72),blocked,ours||gameOwned||view.ReadInt32(44)!=0)
          && !host.HasExited && view.ReadInt32(136)!=0)ok=Control(s,cmd);
      }finally{view.Write(124,ok?cmd:-cmd);}
      if(ok){consumed=true;lastMeta=0;continue;}
     }
     try{
      if(pending!=null && pending.Status!=Windows.Foundation.AsyncStatus.Started){
       var read=pending;pending=null;
       var info=read.GetResults();
       string a=Clean(info.Artist),t2=Clean(info.Title);
       if(t2=="")a="";
       if((t2!="" || player==CustomPlayer.Id) && (t2!=title || a!=artist)){
        title=t2;artist=a;
        PublishTrack(view,ref version,title,artist);
       }
      }
      if(pending!=null && unchecked(now-lastMeta)>4000)pending=null;
      if(pending==null && !blocked && (lastMeta==0 || unchecked(now-lastMeta)>=800)){
       lastMeta=now;pending=s.TryGetMediaPropertiesAsync();
      }
     }catch(Exception){pending=null;}
     if(blocked && state==Status.Playing)consumed=true;
     GameOp op=menu.Poll(now,blocked,routed,gameOwned,ours,gameSong,gamePos,len,pos,state,gameTries,gameTry,view.ReadInt32(108));
     if(blocked || !gameOwned)returning=0;
     else if(returning==0)returning=now;
     else if(unchecked(now-returning)>10000 && op!=GameOp.Forget){
      gameOwned=false;view.Write(92,0);view.Write(100,-3);op=GameOp.None;
     }
     if(op==GameOp.Forget){
      gameOwned=false;view.Write(92,0);
      view.Write(100,ours?4:gameTries>0 && len==gameSong?3:-4);
     }
     if(op==GameOp.Pause && len>0 && (gameTry==0 || unchecked(now-gameTry)>1300) &&
        view.ReadInt32(80)!=0 && !host.HasExited && s.GetPlaybackInfo().Controls.IsPauseEnabled){
      gameTry=now;
      if(Wait(s.TryPauseAsync())){
       menu.Reset();gameSong=len;gamePos=pos;gameOwned=true;gameTries=0;
       view.Write(112,0);view.Write(92,1);view.Write(100,1);
      }else view.Write(100,-1);
     }
     if(op==GameOp.Resume && gameTries>=3 && unchecked(now-gameTry)>2000){
      gameOwned=false;view.Write(92,0);view.Write(100,-3);
     }
     if(op==GameOp.Resume && gameTries<3 && (gameTries==0 || unchecked(now-gameTry)>1500) &&
        !host.HasExited && view.ReadInt32(80)==0 && view.ReadInt32(44)==0){
      gameTry=now;gameTries++;view.Write(112,gameTries);
      bool accepted=Wait(s.TryPlayAsync());
      if(gameTries>=3 && !accepted){gameOwned=false;view.Write(92,0);}
      view.Write(100,accepted?2:-2);

     }
     if(blocked || gameOwned || op==GameOp.Resume){
      view.Write(0,0);view.Write(4,pos);view.Write(8,len);
      view.Write(12,(ours||gameOwned)&&state!=Status.Playing?2:Live(state,age));
      view.Write(0,now);
      if(ours){start=now;playingSince=0;}
      Thread.Sleep(125);continue;
     }
     if(!consumed){
      int action=FirstTune(now,view.ReadInt32(68),view.ReadInt32(72),state,
         s.GetPlaybackInfo().Controls.IsPlayEnabled,ref consumed);
      if(action==1){
       int check=Environment.TickCount;
       if(host.HasExited || !Fresh(check,view.ReadInt32(68),300) ||
          !Fresh(check,view.ReadInt32(72),750)){consumed=false;continue;}
       view.Write(76,-1);
       if(Wait(s.TryPlayAsync()))view.Write(76,1);
       Thread.Sleep(125);continue;
      }
      if(action!=0)view.Write(76,action);
     }
     int id=view.ReadInt32(52);
     if(routed && !ours && view.ReadInt32(24)==1 && Live(state,age)==1 &&
        CanRestart(id,seenSeek,unchecked(now-view.ReadInt32(60)),view.ReadInt32(56),len,pos,state)){
      seenSeek=id;
      bool ok=false;
      try{
       if(s.GetPlaybackInfo().Controls.IsPlaybackPositionEnabled && view.ReadInt32(52)==id)
        ok=Wait(s.TryChangePlaybackPositionAsync(0L));
      }finally{view.Write(64,ok?id:-id);}
      continue;
     }
     bool request=view.ReadInt32(44)==1 && view.ReadInt32(24)==1;
     if(!request)tried=false;
     if(routed && !ours && MayPause(request,tried,state,pos,len) && Live(state,age)==1 &&
        s.GetPlaybackInfo().Controls.IsPauseEnabled && view.ReadInt32(44)==1){
      tried=true;
      if(Wait(s.TryPauseAsync())){
       ours=true;song=len;start=now;last=unchecked(now-1600);attempts=0;playingSince=0;
      }
     }
     if(ours){
      int elapsed=unchecked(now-start);
      if((len>0 && len!=song) || elapsed>157000)ours=false;
      else if(state==Status.Playing){
       if(playingSince==0)playingSince=now;
       if(unchecked(now-playingSince)>2500 && elapsed>3000)ours=false;
      }else{
       playingSince=0;
       if(routed && len==song && Retry(request,state,elapsed,attempts,unchecked(now-last))){
        last=now;attempts++;view.Write(48,view.ReadInt32(48)+1);
        Wait(s.TryPlayAsync());
       }
      }
     }
     view.Write(28,ours?1:0);
     view.Write(0,0);
     view.Write(4,pos);view.Write(8,len);
     view.Write(12,ours && state!=Status.Playing?2:Live(state,age));
     view.Write(0,now);view.Write(104,0);
    }catch(Exception e){if(test){Console.WriteLine(e.Message);return 3;}view.Write(104,e.HResult);Thread.Sleep(250);}
    Thread.Sleep(125);
   }
   try{ExitPause(manager,view);}catch(Exception){}finally{view.Write(84,1);}
   if(view.ReadInt32(524)!=0 && !host.HasExited)return 0;
   string prefix="LibertyAir22-"+host.Id+"-"+view.ReadUInt32(36)+"-";
   int count=Math.Min(view.ReadInt32(40),10000);
   for(int j=1;j<=count;j++)try{
    File.Delete(Path.Combine(Path.GetTempPath(),prefix+j+".mp3"));
   }catch(IOException){}catch(UnauthorizedAccessException){}
  }
  return 0;
 }
}
