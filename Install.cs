using System;
using System.IO;
using System.Text;
using System.Diagnostics;
using System.Linq;
using System.Text.RegularExpressions;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Reflection;
using System.IO.Compression;
using Microsoft.Win32;

static partial class Install {
 public static readonly string[] Players={"Spotify","Media Player","Apple Music","VLC","WMP Legacy","foobar2000","MusicBee","AIMP"};
 public static readonly string[] Files={"LibertyAir2.ini","LibertyAirClock.exe","LibertyAirRoute.exe","LibertyAirScreen.exe","LibertyAirSeed.bin","LibertyAir2.asi"};
 public static readonly string Music=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),@"Rockstar Games\GTA IV\User Music");
 public static readonly string Backups=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"LibertyAir\Backups");
 public static string Ini(string root){return Path.Combine(root,@"plugins\LibertyAir2.ini");}
 public static string Normalize(string dir){
    if(String.IsNullOrWhiteSpace(dir))return "";
    dir=Path.GetFullPath(dir.Trim().Trim('"'));
    if(File.Exists(Path.Combine(dir,"GTAIV.exe")))return dir;
    var child=Path.Combine(dir,"GTAIV");
    return File.Exists(Path.Combine(child,"GTAIV.exe"))?child:dir;
 }
 public static string Detect(){
    var locations=new List<string>();
    foreach(var key in new[]{@"HKEY_LOCAL_MACHINE\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 12210",@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Steam App 12210",@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Rockstar Games\Grand Theft Auto IV"}){
        try{locations.Add((string)Registry.GetValue(key,"InstallLocation",null));locations.Add((string)Registry.GetValue(key,"InstallFolder",null));}catch{}
    }
    var libraries=new List<string>();
    try{libraries.Add((string)Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam","SteamPath",null));}catch{}
    try{libraries.Add((string)Registry.GetValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam","InstallPath",null));}catch{}
    libraries.Add(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),"Steam"));
    foreach(var lib in libraries.Where(x=>!String.IsNullOrEmpty(x)).Distinct().ToArray()){
        try{
            var vdf=File.ReadAllText(Path.Combine(lib,@"steamapps\libraryfolders.vdf"));
            foreach(Match m in Regex.Matches(vdf,"\"path\"\\s*\"([^\"]+)\"",RegexOptions.IgnoreCase))
                libraries.Add(m.Groups[1].Value.Replace(@"\\",@"\"));
        }catch{}
    }
    foreach(var drive in DriveInfo.GetDrives().Where(x=>x.DriveType==DriveType.Fixed))
        libraries.Add(Path.Combine(drive.Name,"SteamLibrary"));
    foreach(var lib in libraries.Where(x=>!String.IsNullOrEmpty(x)).Distinct()){
        try{
           var name="Grand Theft Auto IV";string apps=Path.Combine(lib,"steamapps");
           var acf=Path.Combine(apps,"appmanifest_12210.acf");
           if(File.Exists(acf)){
              Match m=Regex.Match(File.ReadAllText(acf),"\"installdir\"\\s*\"([^\"]+)\"");
              if(m.Success&&m.Groups[1].Value.IndexOfAny(Path.GetInvalidFileNameChars())<0)name=m.Groups[1].Value;
           }
           locations.Add(Path.Combine(apps,"common",name));
        }catch{}
    }
    foreach(string folder in locations)try{
        string dir=Normalize(folder);
        if(dir.Length>0&&File.Exists(Path.Combine(dir,"GTAIV.exe")))return dir;
    }catch{}
    return "";
 }
 public static bool Fusion(string dir){return !String.IsNullOrEmpty(dir)&&File.Exists(Path.Combine(dir,"plugins","GTAIV.EFLC.FusionFix.asi"));}
 public static string CheckGame(string dir){
    if(String.IsNullOrEmpty(dir)||!File.Exists(Path.Combine(dir,"GTAIV.exe")))return "Select the folder containing GTAIV.exe.";
    if(dir.Length>185)return "The game path is too long for the radio plug-in.";
    var v=FileVersionInfo.GetVersionInfo(Path.Combine(dir,"GTAIV.exe"));
    if(v.FileMajorPart!=1||v.FileMinorPart!=2||v.FileBuildPart!=0||v.FilePrivatePart!=59)return "This build supports GTA IV Complete Edition 1.2.0.59.";
    string plugins=Path.Combine(dir,"plugins");
    if(File.Exists(Path.Combine(plugins,"LibertyAir.asi"))||File.Exists(Path.Combine(dir,"LibertyAir2.asi")))return "Disable the duplicate Liberty Air ASI first.";
    if(!new[]{"dinput8.dll","dsound.dll","version.dll","winmm.dll","xlive.dll","d3d9.dll","wininet.dll","binkw32.dll"}.Any(f=>{
        string path=Path.Combine(dir,f);
        if(!File.Exists(path))return false;
        var info=FileVersionInfo.GetVersionInfo(path);
        string text=(info.ProductName+" "+info.FileDescription).Replace("-"," ");
        return text.IndexOf("ASI Loader",StringComparison.OrdinalIgnoreCase)>=0;
    }))return "A compatible ASI loader is required. Check the game folder or install Ultimate ASI Loader.";
    return "";
 }
 [DllImport("kernel32",CharSet=CharSet.Unicode)]static extern int GetPrivateProfileString(string section,string key,string def,StringBuilder data,int length,string path);
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]static extern bool WritePrivateProfileString(string section,string key,string value,string path);
 public static string Read(string path,string key,string fallback){
    var buf=new StringBuilder(512);GetPrivateProfileString("Radio",key,fallback,buf,buf.Capacity,path);return buf.ToString();
 }
 static void Set(string file,string key,string value){
    if(!WritePrivateProfileString("Radio",key,value,file)||Read(file,key,"")!=value)throw new IOException("Unable to save "+key);
 }
 static byte[] Resource(string name){
    using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
    using(var ms=new MemoryStream()){s.CopyTo(ms);return ms.ToArray();}
 }
 public static Dictionary<string,byte[]> Package(){
    var items=new Dictionary<string,byte[]>();
    using(var zip=new ZipArchive(new MemoryStream(Resource("payload")),ZipArchiveMode.Read)){
        foreach(var x in zip.Entries){
            string name=x.FullName.Replace('\\','/');
            if(name=="Silence/")continue;
            if(!Files.Contains(name)&&!Regex.IsMatch(name,@"^Silence/Liberty Air 0[1-5]\.mp3$"))throw new InvalidDataException(name);
            using(var src=x.Open())using(var ms=new MemoryStream()){
                src.CopyTo(ms);if(ms.Length<256)throw new InvalidDataException(name);
                items.Add(name,ms.ToArray());
            }
        }
    }
    if(items.Count!=11)throw new InvalidDataException("Incomplete installer.");
    return items;
 }
 public class Result {public string Backup;public int Changes,Tracks;}
 class Target {public string Path,Temp,Copy;public bool Exists,Track;}
 public static Result Apply(string game,Output output,bool manual,bool accepted,int player,bool launch){
    string issue=CheckGame(game);
    if(issue!="")throw new InvalidOperationException(issue);
    if(string.IsNullOrWhiteSpace(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments)))throw new IOException("Cannot locate Documents.");
    if(Running())throw new InvalidOperationException("Close GTA IV and let Liberty Air finish restoring audio first.");
    Output.Verify(Audio.Read(),output.Id,manual,accepted);
    return Write(game,Music,Backups,output,manual,player,launch,-1);
 }
 static bool Running(){
    foreach(var name in new[]{"GTAIV","LibertyAirScreen","LibertyAirClock","LibertyAirRoute"})
        foreach(var p in Process.GetProcessesByName(name))using(p){if(!p.HasExited)return true;}
    return false;
 }
 static void Guard(string file){
    if(File.Exists(file)&&(File.GetAttributes(file)&FileAttributes.ReparsePoint)!=0)
        throw new IOException("A destination is a link or cloud placeholder. Make the file available locally first.\n"+file);
 }
 static Result Write(string game,string music,string backups,Output output,bool manual,int player,bool launch,int failAfter){
    if(player<0||player>=Players.Length)throw new ArgumentException("Invalid music app");
    var data=Package();
    string id=Guid.NewGuid().ToString("N");
    string backup=Path.Combine(backups,DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+id.Substring(0,8));
    string plugins=Path.Combine(game,"plugins");
    var staged=new List<Target>();var committed=new List<Target>();
    var result=new Result{Backup=backup};
    try{
       foreach(string name in Files.Concat(data.Keys.Where(n=>n.StartsWith("Silence/")))){
          bool track=name.StartsWith("Silence/");
          string baseName=Path.GetFileName(name),dest=Path.Combine(track?music:plugins,baseName);
          bool exists=File.Exists(dest);
          if(exists&&File.ReadAllBytes(dest).SequenceEqual(data[name])&&name!="LibertyAir2.ini")continue;
          if(track&&exists)throw new IOException("A different song already uses a reserved name. No songs were overwritten.\n"+dest);
          Guard(dest);
          Directory.CreateDirectory(Path.GetDirectoryName(dest));
          var item=new Target{Path=dest,Exists=exists,Track=track,Copy=Path.Combine(backup,baseName),Temp=dest+"."+id+".tmp"};
          staged.Add(item);
          if(exists&&name=="LibertyAir2.ini")File.Copy(dest,item.Temp);
          else using(var f=new FileStream(item.Temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){f.Write(data[name],0,data[name].Length);}
          if(name=="LibertyAir2.ini"){
             Set(item.Temp,"MusicApp",player.ToString());Set(item.Temp,"OpenMusicApp",launch?"1":"0");
             Set(item.Temp,"OutputMode",manual?"1":"0");Set(item.Temp,"OutputDeviceId",output.Id);
             Set(item.Temp,"Live","1");
             if(exists&&File.ReadAllBytes(dest).SequenceEqual(File.ReadAllBytes(item.Temp))){
                 File.Delete(item.Temp);staged.Remove(item);
             }
          }
       }
       if(staged.Count==0){result.Backup="";return result;}
       Directory.CreateDirectory(backup);
       var manifest=new List<string>{"Liberty Air 4.0.2 rollback","Close GTA IV before restoring. Copy each saved file to its original path. Remove new files only if unchanged."};
       foreach(string f in Files){
          string path=Path.Combine(plugins,f);
          if(!File.Exists(path))continue;
          string copy=Path.Combine(backup,f);File.Copy(path,copy);
          if(!File.ReadAllBytes(path).SequenceEqual(File.ReadAllBytes(copy)))throw new IOException("Backup verification failed.");
          manifest.Add("Saved    "+path);
       }
       foreach(var t in staged.Where(x=>!x.Exists))manifest.Add("New      "+t.Path);
       File.WriteAllLines(Path.Combine(backup,"Restore.txt"),manifest);
       if(failAfter<0){
          if(Running())throw new IOException("Close the game before installing.");
          Output.Verify(Audio.Read(),output.Id,manual,true);
       }
       foreach(var item in staged){
          var expected=File.ReadAllBytes(item.Temp);
          if(item.Exists)File.Replace(item.Temp,item.Path,null);else File.Move(item.Temp,item.Path);
          committed.Add(item);
          if(!File.ReadAllBytes(item.Path).SequenceEqual(expected)||failAfter==committed.Count)throw new IOException("File verification failed.");
          result.Changes++;if(item.Track)result.Tracks++;
       }
       // A snapshot becomes eligible for restore only after every write succeeds.
       File.WriteAllLines(Path.Combine(backup,"Complete.tmp"),
           Files.Where(f=>File.Exists(Path.Combine(backup,f))).Select(f=>f+" "+Digest(Path.Combine(backup,f))));
       File.Move(Path.Combine(backup,"Complete.tmp"),Path.Combine(backup,"Complete.txt"));
       return result;
    }catch(Exception err){
       bool restored=true;
       committed.Reverse();
       foreach(var t in committed)try{
          if(t.Exists)File.Copy(t.Copy,t.Path,true);else File.Delete(t.Path);
       }catch{restored=false;}
       if(!restored)throw new IOException("Rollback needs attention. Backups are in "+backup,err);
       throw;
    }finally{
       foreach(var t in staged)try{if(File.Exists(t.Temp))File.Delete(t.Temp);}catch{}
    }
 }
}
