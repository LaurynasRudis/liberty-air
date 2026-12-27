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
 // These IDs are persisted in existing INIs. Presentation order is independent.
 public static readonly string[] Players={"Spotify","Windows Media Player","Apple Music","VLC","WMP Legacy","foobar2000","MusicBee","AIMP","Custom desktop app","Amazon Music","TIDAL"};
 public static string[] PlayerChoices(int saved){
    var order=new List<int>{0,2,9,10,1,3};
    if(saved>=4&&saved<=7)order.Add(saved);
    order.Add(CustomPlayer.Id);
    return order.Select(id=>Players[id]).ToArray();
 }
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
 static IEnumerable<string> RegistryPaths(string subkey,params string[] values){
    foreach(var hive in new[]{RegistryHive.LocalMachine,RegistryHive.CurrentUser})
    foreach(var view in new[]{RegistryView.Registry64,RegistryView.Registry32}){
       var paths=new List<string>();
       try{
          using(var root=RegistryKey.OpenBaseKey(hive,view))
          using(var key=root.OpenSubKey(@"SOFTWARE\"+subkey)){
             if(key!=null)foreach(string value in values)paths.Add(key.GetValue(value) as string);
          }
       }catch(System.Security.SecurityException){}catch(UnauthorizedAccessException){}catch(IOException){}
       foreach(string path in paths)if(!String.IsNullOrWhiteSpace(path))yield return path;
    }
 }
 static bool LocalPath(string path){
    return !String.IsNullOrWhiteSpace(path) && Regex.IsMatch(path,@"^[A-Za-z]:[\\/]");
 }
 public static string Detect(){string source;return DetectGame(out source);}
 public static string DetectGame(out string source){
    const string uninstall=@"Microsoft\Windows\CurrentVersion\Uninstall\";
    var steam=RegistryPaths(uninstall+"Steam App 12210","InstallLocation","InstallFolder");
    var rockstar=new List<string>();
    foreach(string title in new[]{"Grand Theft Auto IV","Grand Theft Auto IV Complete Edition","GTA IV"}){
        rockstar.AddRange(RegistryPaths(@"Rockstar Games\"+title,"InstallFolder","InstallLocation","InstallPath"));
        rockstar.AddRange(RegistryPaths(uninstall+title,"InstallLocation","InstallFolder"));
    }
    var roots=RegistryPaths(@"Valve\Steam","SteamPath","InstallPath").ToList();
    foreach(var special in new[]{Environment.SpecialFolder.ProgramFiles,Environment.SpecialFolder.ProgramFilesX86}){
        var dir=Environment.GetFolderPath(special);
        if(!LocalPath(dir))continue;
        roots.Add(Path.Combine(dir,"Steam"));
        rockstar.Add(Path.Combine(dir,@"Rockstar Games\Grand Theft Auto IV"));
    }
    foreach(var drive in DriveInfo.GetDrives().Where(x=>x.DriveType==DriveType.Fixed)){
        roots.Add(Path.Combine(drive.Name,"SteamLibrary"));
        rockstar.Add(Path.Combine(drive.Name,@"Rockstar Games\Grand Theft Auto IV"));
    }
    return FindGame(steam,roots,rockstar,out source);
 }
 static string FindGame(IEnumerable<string> steam,IEnumerable<string> roots,IEnumerable<string> rockstar,out string source){
    var locations=steam.ToList();
    var libraries=roots.Where(LocalPath).Distinct(StringComparer.OrdinalIgnoreCase).ToList();
    foreach(string root in libraries.ToArray()){
        try{
            var file=Path.Combine(root,@"steamapps\libraryfolders.vdf");
            if(!File.Exists(file))continue;
            foreach(Match m in Regex.Matches(File.ReadAllText(file),"\"(?:path|[0-9]+)\"\\s*\"([^\"]+)\"",RegexOptions.IgnoreCase)){
                var path=m.Groups[1].Value.Replace(@"\\",@"\");
                if(LocalPath(path))libraries.Add(path);
            }
        }catch(IOException){}catch(UnauthorizedAccessException){}catch(ArgumentException){}
    }
    var defaults=new List<string>();
    foreach(var lib in libraries.Distinct(StringComparer.OrdinalIgnoreCase)){
        try{
           var common=Path.Combine(lib,@"steamapps\common");
           defaults.Add(Path.Combine(common,"Grand Theft Auto IV"));
           var acf=Path.Combine(lib,@"steamapps\appmanifest_12210.acf");
           if(!File.Exists(acf))continue;
           Match m=Regex.Match(File.ReadAllText(acf),"\"installdir\"\\s*\"([^\"]+)\"",RegexOptions.IgnoreCase);
           var name=m.Groups[1].Value;
           if(name.Length>0 && name!="." && name!=".." && name.IndexOfAny(Path.GetInvalidFileNameChars())<0)
               locations.Add(Path.Combine(common,name));
        }catch(IOException){}catch(UnauthorizedAccessException){}catch(ArgumentException){}
    }
    source="";string fallback="";
    var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    foreach(var group in new[]{locations,rockstar,defaults})
    foreach(string folder in group)try{
        if(folder==null || !LocalPath(folder.Trim().Trim('"')))continue;
        string dir=Normalize(folder);
        if(!seen.Add(dir)||!File.Exists(Path.Combine(dir,"GTAIV.exe")))continue;
        string label=group==rockstar?"Rockstar Games":"Steam";
        if(fallback==""){fallback=dir;source=label;}
        if(CheckGame(dir)==""){source=label;return dir;}
    }catch(IOException){}catch(UnauthorizedAccessException){}catch(ArgumentException){}catch(NotSupportedException){}
    return fallback;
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
    var buf=new StringBuilder(2048);GetPrivateProfileString("Radio",key,fallback,buf,buf.Capacity,path);return buf.ToString();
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
 public static Result Apply(string game,Output output,bool manual,bool accepted,int player,bool launch,string custom=""){
    string issue=CheckGame(game);
    if(issue!="")throw new InvalidOperationException(issue);
    if(string.IsNullOrWhiteSpace(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments)))throw new IOException("Cannot locate Documents.");
    if(Running())throw new InvalidOperationException("Close GTA IV and let Liberty Air finish restoring audio first.");
    Output.Verify(Audio.Read(),output.Id,manual,accepted);
    return Write(game,Music,Backups,output,manual,player,launch,-1,custom);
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
 static Result Write(string game,string music,string backups,Output output,bool manual,int player,bool launch,int failAfter,string custom=""){
    if(player==CustomPlayer.Id&&!CustomPlayer.Valid(custom))throw new IOException("Select the player’s local .exe file.");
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
             Set(item.Temp,"MusicApp",player.ToString());
             if(player==CustomPlayer.Id && CustomPlayer.Read(item.Temp)!=custom)
                 Set(item.Temp,"CustomPlayer",CustomPlayer.Encode(custom));
             Set(item.Temp,player==CustomPlayer.Id?"OpenCustomApp":"OpenMusicApp",launch?"1":"0");
             Set(item.Temp,"OutputMode",manual?"1":"0");Set(item.Temp,"OutputDeviceId",output.Id);
             Set(item.Temp,"Live","1");
             if(exists&&File.ReadAllBytes(dest).SequenceEqual(File.ReadAllBytes(item.Temp))){
                 File.Delete(item.Temp);staged.Remove(item);
             }
          }
       }
       if(staged.Count==0){result.Backup="";return result;}
       Directory.CreateDirectory(backup);
       var manifest=new List<string>{"Liberty Air 4.2.0 rollback","Close GTA IV before restoring. Copy each saved file to its original path. Remove new files only if unchanged."};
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
