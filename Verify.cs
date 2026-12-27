using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
static partial class Install {
 static void Assert(bool ok,string msg){if(!ok)throw new Exception(msg);}
 static void Reject(Action act){try{act();}catch(InvalidOperationException){return;}throw new Exception("Protection missed");}
 public static int Main(string[] args){
  try{
    if(args.Length>0){
      string dir=Detect();Console.WriteLine("Game "+dir+" check "+CheckGame(dir));
      Console.WriteLine("Music "+Music);
      var devices=Audio.Read();
      foreach(var d in devices)Console.WriteLine(d.Label+" selectable="+d.Valid+" VB="+d.Cable);
      Assert(dir.Length>0&&CheckGame(dir)==""&&devices.Any(x=>x.Cable&&x.Valid),"No valid real configuration");
      File.WriteAllText("probe.id",devices.First(x=>x.Cable&&x.Valid).Id);
      return 0;
    }
    var a=new Output{Name="Unused jack",Id="{0.0.0.00000000}.{11223344-2222-3333-4444-555555555555}"};
    var b=new Output{Name="CABLE Input (VB-Audio Virtual Cable)",Id="{0.0.0.00000000}.{11223344-2222-3333-4444-555555555556}"};
    var outputs=new[]{a,b};
    Reject(()=>Output.Verify(outputs,a.Id,true,false));
    Reject(()=>Output.Verify(outputs,a.Id,false,true));
    Reject(()=>Output.Verify(outputs,"none",true,true));
    a.Busy=true;Reject(()=>Output.Verify(outputs,a.Id,true,true));a.Busy=false;
    a.Default=true;Reject(()=>Output.Verify(outputs,a.Id,true,true));a.Default=false;
    a.Unknown=true;Reject(()=>Output.Verify(outputs,a.Id,true,true));a.Unknown=false;
    Output.Verify(outputs,a.Id,true,true);Output.Verify(outputs,b.Id,false,false);
    Console.WriteLine("PASS default, active, unknown, missing, unconfirmed and wrong-mode outputs blocked");
    string baseDir=Path.GetFullPath("fixture-"+Guid.NewGuid().ToString("N"));
    var choices=PlayerChoices(0);
    Assert(choices.SequenceEqual(new[]{"Spotify","Apple Music","Amazon Music","TIDAL","Windows Media Player","VLC","Custom desktop app"}),"curated app order");
    for(int savedId=0;savedId<Players.Length;savedId++)
       Assert(PlayerChoices(savedId).Count(label=>label==Players[savedId])==1,"saved app preserved");
    Console.WriteLine("PASS curated player list and stable legacy selections");
    var empty=new string[0];string source;
    string steam=Path.Combine(baseDir,"Steam"),lib=Path.Combine(baseDir,"Extra Games");
    var apps=Directory.CreateDirectory(Path.Combine(steam,"steamapps")).FullName;
    var gameFolder=Directory.CreateDirectory(Path.Combine(lib,@"steamapps\common\GTA IV CE\GTAIV")).FullName;
    var launcher=Directory.CreateDirectory(Path.Combine(baseDir,@"Rockstar Games\Grand Theft Auto IV")).FullName;
    var fixture=System.Reflection.Assembly.GetExecutingAssembly().Location;
    File.Copy(fixture,Path.Combine(gameFolder,"GTAIV.exe"));
    File.Copy(fixture,Path.Combine(launcher,"GTAIV.exe"));
    File.WriteAllText(Path.Combine(lib,@"steamapps\appmanifest_12210.acf"),"\"installdir\" \"GTA IV CE\"");
    Assert(FindGame(empty,new[]{lib},empty,out source)==gameFolder&&source=="Steam","Steam primary");
    foreach(string field in new[]{"path","1"}){
       File.WriteAllText(Path.Combine(apps,"libraryfolders.vdf"),"\""+field+"\" \""+lib.Replace(@"\",@"\\")+"\"");
       Assert(FindGame(empty,new[]{steam},empty,out source)==gameFolder&&source=="Steam","Steam library");
    }
    Assert(FindGame(new[]{Path.Combine(baseDir,"stale")},empty,new[]{launcher},out source)==launcher&&source=="Rockstar Games","Rockstar folder");
    Assert(FindGame(empty,empty,new[]{Path.GetDirectoryName(gameFolder)},out source)==gameFolder,"nested Rockstar");
    Assert(FindGame(empty,empty,empty,out source)==""&&source=="","no game");
    Console.WriteLine("PASS Steam primary and additional libraries, Rockstar direct and nested, stale and missing folders");
    string customGame=Path.Combine(baseDir,"Custom"),testIni=Ini(customGame);
    string testMusic=Path.Combine(baseDir,"Tracks"),testBack=Path.Combine(baseDir,"Copies");
    string testPlayer=Path.Combine(baseDir,"My Player.exe");
    File.Copy(Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"airtest.exe"),testPlayer);
    Assert(!CustomPlayer.Valid("cmd.exe")&&!CustomPlayer.Valid(testPlayer+" /flag"),"No shell or arguments");
    Write(customGame,testMusic,testBack,b,false,CustomPlayer.Id,false,0,testPlayer);
    Assert(CustomPlayer.Read(testIni)==testPlayer && Read(testIni,"OpenCustomApp","")=="0","custom app manual");
    Assert(Write(customGame,testMusic,testBack,b,false,CustomPlayer.Id,false,0,testPlayer).Changes==0,"stable selection");
    Write(customGame,testMusic,testBack,b,false,CustomPlayer.Id,true,0,testPlayer);
    Write(customGame,testMusic,testBack,b,false,0,false,0);
    Assert(Read(testIni,"OpenCustomApp","")=="1" && Read(testIni,"OpenMusicApp","")=="0","independent launch");
    var test=new System.Diagnostics.ProcessStartInfo(testPlayer,"--custom-player"){UseShellExecute=false,WorkingDirectory=Path.GetDirectoryName(testIni)};
    using(var child=System.Diagnostics.Process.Start(test)){
       Assert(child.WaitForExit(10000)&&child.ExitCode==0,"custom player bridge");
    }
    var beforePicker=File.ReadAllBytes(testIni);
    Assert(!CustomPlayer.SaveChoice(testIni,testPlayer,null)&&File.ReadAllBytes(testIni).SequenceEqual(beforePicker),"cancel picker");
    bool refused=false;
    try{CustomPlayer.SaveChoice(testIni,"nonexistent.exe",true);}catch(IOException){refused=true;}
    Assert(refused&&File.ReadAllBytes(testIni).SequenceEqual(beforePicker),"reject invalid .exe");
    string secondPlayer=Path.Combine(baseDir,"Second Player.exe");
    File.Copy(testPlayer,secondPlayer);
    Assert(CustomPlayer.SaveChoice(testIni,testPlayer,true)&&CustomPlayer.AutoOpen(testIni,testPlayer),"picker auto");
    Assert(!CustomPlayer.AutoOpen(testIni,secondPlayer)&&Read(testIni,"MusicApp","")=="8"&&Read(testIni,"OpenMusicApp","")=="0","picker isolation");
    string secondIni=Path.Combine(Path.GetDirectoryName(testIni),"Second.ini");
    File.Copy(testIni,secondIni);
    Assert(CustomPlayer.SaveChoice(secondIni,secondPlayer,false)&&CustomPlayer.Read(secondIni)==secondPlayer&&!CustomPlayer.AutoOpen(secondIni,secondPlayer),"second player");
    test.Arguments="--picker-result";
    using(var child=System.Diagnostics.Process.Start(test)){
       Assert(child.WaitForExit(10000)&&child.ExitCode==0,"live picker result");
    }
    Assert(CustomPlayer.Read(testIni)==secondPlayer&&Read(testIni,"OpenCustomApp","")=="0","same INI replaced");
    CustomPlayer.SaveChoice(testIni,testPlayer,true);
    foreach(int id in new[]{9,10,4,5,6,7}){
        Write(customGame,testMusic,testBack,b,false,id,false,0);
        Assert(Read(testIni,"MusicApp","")==id.ToString(),"player ID roundtrip");
    }
    for(int attempt=0;;attempt++){
       try{File.Move(testPlayer,testPlayer+".moved");break;}
       catch(IOException){if(attempt>=20)throw;System.Threading.Thread.Sleep(50);}
    }
    Assert(CustomPlayer.Read(testIni)=="","missing custom app");
    Set(testIni,"CustomPlayer","plain.exe");
    Assert(CustomPlayer.Read(testIni)=="","invalid custom choice");
    Console.WriteLine("PASS custom player setup, path binding, opt-in, preset switching and missing file");
    var music=Path.Combine(baseDir,"Documents","User Music");var back=Path.Combine(baseDir,"backups");
    var game=Path.Combine(baseDir,"GTA IV");string ini=Ini(game);
    Directory.CreateDirectory(music);var other=Path.Combine(music,"Owner.mp3");File.WriteAllText(other,"mine");
    var first=Write(game,music,back,a,true,1,false,0);
    Assert(first.Changes==11&&first.Tracks==5&&Read(ini,"OutputDeviceId","")==a.Id&&Read(ini,"OutputMode","")=="1","install");
    Assert(Write(game,music,back,a,true,1,false,0).Changes==0,"repeat");
    var asi=Path.Combine(game,@"plugins\LibertyAir2.asi");
    File.WriteAllText(asi,"old plugin");Set(ini,"LiveLevel","157");var original=File.ReadAllBytes(ini);
    bool failed=false;try{Write(game,music,back,b,false,0,true,2);}catch(IOException){failed=true;}
    Assert(failed&&File.ReadAllBytes(ini).SequenceEqual(original)&&File.ReadAllText(asi)=="old plugin","rollback");
    var next=Write(game,music,back,b,false,0,true,0);
    Assert(next.Changes==2&&next.Tracks==0&&File.ReadAllBytes(Path.Combine(next.Backup,"LibertyAir2.ini")).SequenceEqual(original),"backup");
    Assert(Read(ini,"OutputDeviceId","")==b.Id&&Read(ini,"MusicApp","")=="0"&&Read(ini,"LiveLevel","")=="157","upgrade");
    var song=Path.Combine(music,"Liberty Air 03.mp3");File.WriteAllText(song,"other");failed=false;
    try{Write(game,music,back,b,false,5,true,0);}catch(IOException){failed=true;}
    Assert(failed&&Read(ini,"MusicApp","")=="0"&&File.ReadAllText(song)=="other"&&File.ReadAllText(other)=="mine","song protection");
    Assert(!Directory.GetFiles(baseDir,"*.tmp",SearchOption.AllDirectories).Any(),"temp files");
    Console.WriteLine("PASS fresh, repeat, partial failure rollback, backup, profile swap, preferences and music collisions");
    // Remove a fresh install and preserve a replaced music file, unrelated mods and user files.
    var ff=Path.Combine(game,@"plugins\GTAIV.EFLC.FusionFix.asi");
    var loader=Path.Combine(game,"dinput8.dll");
    var tags=Path.Combine(game,@"plugins\LibertyAir.ZiT.dat");
    File.WriteAllText(ff,"unchanged");File.WriteAllText(loader,"unchanged");File.WriteAllText(tags,"tags");
    var before=File.ReadAllBytes(ini);
    failed=false;try{RemoveCore(game,music,back,"",8);}catch(IOException){failed=true;}
    Assert(failed&&File.Exists(asi)&&File.ReadAllBytes(ini).SequenceEqual(before)&&File.ReadAllText(tags)=="tags"&&Directory.GetFiles(music).Length==6,"interrupted uninstall");
    var removed=RemoveCore(game,music,back,"",0);
    Assert(removed.Tracks==4&&!File.Exists(asi)&&!File.Exists(ini)&&!File.Exists(tags),"full removal");
    Assert(File.ReadAllText(Path.Combine(removed.Backup,"LibertyAir.ZiT.dat"))=="tags"&&File.ReadAllBytes(Path.Combine(removed.Backup,"LibertyAir2.ini")).SequenceEqual(before),"safety copy");
    Assert(File.ReadAllText(ff)=="unchanged"&&File.ReadAllText(loader)=="unchanged"&&File.ReadAllText(other)=="mine"&&File.ReadAllText(song)=="other","unrelated files");
    Console.WriteLine("PASS removal, interrupted uninstall, unrelated mods, replaced music, settings and tag backup");
    game=Path.Combine(baseDir,"Second");music=Path.Combine(baseDir,"SecondMusic");ini=Ini(game);
    Directory.CreateDirectory(Path.GetDirectoryName(ini));Directory.CreateDirectory(music);
    var existingSong=Path.Combine(music,"Liberty Air 01.mp3");
    File.WriteAllBytes(existingSong,Package()["Silence/Liberty Air 01.mp3"]);
    File.WriteAllText(ini,"[Radio]\r\nLiveLevel=103\r\n");var untouched=File.ReadAllBytes(ini);
    Write(game,music,back,a,true,6,false,0);
    var configured=File.ReadAllBytes(ini);
    var updated=Write(game,music,back,b,false,3,true,0);
    var after=File.ReadAllBytes(ini);
    var prev=Recent(game,back,Package());
    Assert(prev.CanRestore&&prev.Folder==updated.Backup,"restore discovery");
    failed=false;try{RemoveCore(game,music,back,prev.Folder,3);}catch(IOException){failed=true;}
    Assert(failed&&File.ReadAllBytes(ini).SequenceEqual(after),"rollback safety");
    var backupIni=Path.Combine(prev.Folder,"LibertyAir2.ini");File.AppendAllText(backupIni,"tampered");
    failed=false;try{RemoveCore(game,music,back,prev.Folder,0);}catch(IOException){failed=true;}
    Assert(failed&&File.ReadAllBytes(ini).SequenceEqual(after),"reject altered backup");
    File.WriteAllBytes(backupIni,configured);
    RemoveCore(game,music,back,prev.Folder,0);
    Assert(File.ReadAllBytes(ini).SequenceEqual(configured)&&!Recent(game,back,Package()).CanRestore,"restore");
    Write(game,music,back,b,false,2,false,0);
    var complete=RemoveCore(game,music,back,"",0);
    Assert(complete.Tracks==4&&File.Exists(existingSong)&&File.ReadAllBytes(ini).SequenceEqual(untouched),"preserve originals across upgrade");
    Console.WriteLine("PASS exact preferences, interrupted restore, corrupt backup, prior tracks, isolated histories");
    game=Path.Combine(baseDir,"Manual");music=Path.Combine(baseDir,"OldMusic");
    Write(game,music,back,b,false,2,true,0);
    var testAsi=Path.Combine(game,@"plugins\LibertyAir2.asi");var saved=File.ReadAllBytes(testAsi);File.WriteAllText(testAsi,"unknown");
    failed=false;try{RemoveCore(game,music,back,"",0);}catch(IOException){failed=true;}
    Assert(failed&&File.Exists(Ini(game))&&File.ReadAllText(testAsi)=="unknown","unknown binaries");
    File.WriteAllBytes(testAsi,saved);
    var earlier=Write(game,music,back,a,true,1,false,0);
    var note=Path.Combine(earlier.Backup,"Restore.txt");
    Assert(File.ReadLines(note).First()=="Liberty Air 1.0 rollback","public release number");
    File.WriteAllText(note,File.ReadAllText(note).Replace(ReleaseInfo.Receipt,"Liberty Air 4.2.0 rollback"));
    Assert(Recent(game,back,Package()).CanRestore,"4.2.0 rollback");
    File.WriteAllText(note,File.ReadAllText(note).Replace("4.2.0 rollback","4.1.1 rollback"));
    Assert(Recent(game,back,Package()).CanRestore,"4.1.1 rollback");
    File.WriteAllText(note,File.ReadAllText(note).Replace("4.1.1 rollback","4.1.0 rollback"));
    Assert(Recent(game,back,Package()).CanRestore,"4.1.0 rollback");
    File.WriteAllText(note,File.ReadAllText(note).Replace("4.1.0 rollback","4.0.3 rollback"));
    Assert(Recent(game,back,Package()).CanRestore,"4.0.3 rollback");
    File.WriteAllText(note,File.ReadAllText(note).Replace("4.0.3 rollback","4.0.2 rollback"));
    Assert(Recent(game,back,Package()).CanRestore,"4.0.2 rollback");
    File.WriteAllText(note,File.ReadAllText(note).Replace("4.0.2 rollback","4.0.1 rollback")+"\nNew      "+other);
    File.Delete(Path.Combine(earlier.Backup,"Complete.txt"));
    RemoveCore(game,music,back,earlier.Backup,0);
    Assert(Read(Ini(game),"MusicApp","")=="2"&&File.ReadAllText(other)=="mine","legacy rollback");
    Assert(RemoveCore(game,music,Path.Combine(baseDir,"NoReceipts"),"",0).Tracks==5,"legacy removal");
    Console.WriteLine("PASS older 4.0.1 backup, manual install, third-party binary protection and fixed paths");
    Console.WriteLine("Fixture "+baseDir);return 0;
  }catch(Exception e){Console.Error.WriteLine(e);return 1;}
 }
}
