using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Security.Cryptography;
using System.Collections.Generic;

// Restrict all writes to fixed Liberty Air filenames. Restore.txt only identifies
// a snapshot. Never treat a path in that file as an instruction to write there.
static partial class Install {
 static string Digest(string file){
    using(var sha=SHA256.Create())using(var f=File.OpenRead(file))
        return BitConverter.ToString(sha.ComputeHash(f)).Replace("-","");
 }
 static bool Matches(string path,byte[] bytes){
    return File.Exists(path)&&new FileInfo(path).Length==bytes.Length&&File.ReadAllBytes(path).SequenceEqual(bytes);
 }
 static bool Recognized(string path,string file,Dictionary<string,byte[]> package){
    int i=Array.IndexOf(BinaryNames,file);
    if(i<0||!File.Exists(path))return false;
    if(Matches(path,package[file]))return true;
    if(new FileInfo(path).Length>4*1024*1024)return false;
    string code=Digest(path);return Legacy.Any(row=>row[i]==code);
 }
 static bool Same(string a,string b){return String.Equals(a,b,StringComparison.OrdinalIgnoreCase);}
 public static bool Installed(string game){
    if(String.IsNullOrWhiteSpace(game)||!File.Exists(Path.Combine(game,"GTAIV.exe")))return false;
    string p=Path.Combine(game,"plugins");
    return File.Exists(Path.Combine(p,"LibertyAir2.asi"))||
       (File.Exists(Ini(game))&&BinaryNames.Any(f=>File.Exists(Path.Combine(p,f))));
 }
 static bool IsFolderLink(string path){
    return Directory.Exists(path)&&(File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0;
 }
 public sealed class History {
    public string Folder;
    public string[] Notes;
    public bool CanRestore;
    public bool NewInstall;
 }
 static History Recent(string game,string backups,Dictionary<string,byte[]> data,bool origin=false){
    if(!Directory.Exists(backups))return null;
    string target=Path.Combine(game,"plugins","LibertyAir2.asi");
    foreach(var dir in Directory.GetDirectories(backups).OrderByDescending(d=>Directory.GetCreationTimeUtc(d))){
       if(IsFolderLink(dir))continue;
       string note=Path.Combine(dir,"Restore.txt"),commit=Path.Combine(dir,"Complete.txt");
       if(!File.Exists(note)||new FileInfo(note).Length>65536)continue;
       var lines=File.ReadAllLines(note);
       if(lines.Length==0)continue;
       if(lines[0]=="Liberty Air uninstall"&&lines.Any(l=>Same(l,"Removed  "+target))&&File.Exists(commit))return null;
       bool legacy=lines[0]=="Liberty Air 4.0.1 rollback";
       bool recognized=lines[0]==ReleaseInfo.Receipt || lines[0]=="Liberty Air 4.2.0 rollback" ||
           lines[0]=="Liberty Air 4.1.1 rollback" || lines[0]=="Liberty Air 4.1.0 rollback" ||
           lines[0]=="Liberty Air 4.0.3 rollback" || lines[0]=="Liberty Air 4.0.2 rollback";
       if(!legacy&&(!recognized||!File.Exists(commit)))continue;
       if(File.Exists(Path.Combine(dir,"Restored.txt")))continue;
       if(!lines.Any(l=>Same(l,"Saved    "+target)||Same(l,"New      "+target)))continue;
       var entry=new History{Folder=dir,Notes=lines,NewInstall=lines.Any(l=>Same(l,"New      "+target))};
       if(entry.NewInstall)return entry;
       if(origin)continue;
       var hashes=legacy?new string[0]:File.ReadAllLines(commit);
       foreach(var name in Files){
          string path=Path.Combine(dir,name);
          if(!lines.Any(l=>Same(l,"Saved    "+Path.Combine(game,"plugins",name)))||!File.Exists(path))return entry;
          Guard(path);
          if(!legacy&&!hashes.Contains(name+" "+Digest(path)))return entry;
          if(name!="LibertyAir2.ini"&&!Recognized(path,name,data))return entry;
       }
       entry.CanRestore=true;
       return entry;
    }
    return null;
 }
 public static string RestoreAvailable(string game){
    var h=Recent(game,Backups,Package());
    return h!=null&&h.CanRestore?h.Folder:"";
 }
 public static Result Remove(string game,string requested){
    if(!Installed(game))throw new InvalidOperationException("Select the GTA IV folder containing Liberty Air.");
    if(Running())throw new InvalidOperationException("Close GTA IV and let Liberty Air finish restoring the player's audio route. If the player closed first, reopen it briefly.");
    if(String.IsNullOrWhiteSpace(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments)))throw new IOException("Cannot locate Documents.");
    return RemoveCore(game,Music,Backups,requested,-1);
 }
 sealed class Removal {
    public string Dest,Copy,Hash,Source,Stage;
    public bool Track;
 }
 static Result RemoveCore(string game,string music,string backups,string requested,int failAfter){
    var data=Package();
    bool rollback=!String.IsNullOrEmpty(requested);
    string plugins=Path.Combine(game,"plugins");
    if(IsFolderLink(plugins))throw new IOException("The plug-ins folder is a link. Check its location before removing files.");
    var history=Recent(game,backups,data,!rollback);
    if(rollback&&(history==null||!history.CanRestore||!Same(requested,history.Folder)))
       throw new IOException("The previous backup has changed or is incomplete. No files were modified.");
    var plan=new List<Removal>();var done=new List<Removal>();
    var token=Guid.NewGuid().ToString("N");
    string backup=Path.Combine(backups,DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+token.Substring(0,8));
    var result=new Result{Backup=backup};
    var names=rollback?Files:Files.Concat(new[]{"LibertyAir2.log","LibertyAir.ZiT.dat"}).ToArray();
    foreach(string name in names){
       string dst=Path.Combine(plugins,name);
       bool exists=File.Exists(dst);
       if(!exists&&!rollback)continue;
       Guard(dst);
       if(exists&&BinaryNames.Contains(name)&&!Recognized(dst,name,data))
           throw new IOException("Unrecognized or modified file. Nothing was removed.\n"+dst);
       string previous=rollback?Path.Combine(history.Folder,name):null;
       if(!rollback&&name=="LibertyAir2.ini"&&history!=null&&history.NewInstall&&history.Notes.Any(l=>Same(l,"Saved    "+dst))){
           previous=Path.Combine(history.Folder,name);Guard(previous);
           if(!File.Exists(previous))throw new IOException("The original settings backup is missing.");
           string marker=Path.Combine(history.Folder,"Complete.txt");
           if(File.Exists(marker)&&!File.ReadAllLines(marker).Contains(name+" "+Digest(previous)))
               throw new IOException("The original settings backup has changed.");
       }
       plan.Add(new Removal{Dest=dst,Source=previous,Hash=exists?Digest(dst):null});
    }
    if(!rollback){
       foreach(var pair in data.Where(k=>k.Key.StartsWith("Silence/"))){
          string path=Path.Combine(music,Path.GetFileName(pair.Key));
          if(history!=null&&history.NewInstall&&!history.Notes.Any(l=>Same(l,"New      "+path)))continue;
          if(!Matches(path,pair.Value))continue;
          Guard(path);
          plan.Add(new Removal{Dest=path,Track=true,Hash=Digest(path)});
       }
    }
    if(plan.Count==0)throw new IOException("Liberty Air files were not found.");
    Directory.CreateDirectory(backup);
    var notes=new List<string>{rollback?"Liberty Air rollback safety copy":"Liberty Air uninstall",
       "To undo, close GTA IV and put the files from this folder back at the corresponding paths."};
    try {
       foreach(var item in plan){
          if(item.Hash!=null){
             item.Copy=Path.Combine(backup,Path.GetFileName(item.Dest));
             File.Copy(item.Dest,item.Copy);
             if(Digest(item.Copy)!=item.Hash)throw new IOException("Could not verify the safety copy.");
             notes.Add("Removed  "+item.Dest);
          }else notes.Add("New      "+item.Dest);
          if(item.Source!=null){
             item.Stage=item.Dest+"."+token+".tmp";
             File.Copy(item.Source,item.Stage);
             if(Digest(item.Stage)!=Digest(item.Source))throw new IOException("Restore verification failed.");
          }
       }
       File.WriteAllLines(Path.Combine(backup,"Restore.txt"),notes);
       if(failAfter<0&&Running())throw new IOException("Close the game before continuing.");
       foreach(var item in plan){
          if(item.Hash!=null&&(!File.Exists(item.Dest)||Digest(item.Dest)!=item.Hash))throw new IOException("A file changed during removal. Please try again.");
          if(item.Source==null)File.Delete(item.Dest);
          else if(item.Hash!=null)File.Replace(item.Stage,item.Dest,null);
          else File.Move(item.Stage,item.Dest);
          done.Add(item);
          if(item.Source!=null&&Digest(item.Dest)!=Digest(item.Source))throw new IOException("Restore verification failed.");
          if(done.Count==failAfter)throw new IOException("Simulated interruption");
          result.Changes++;if(item.Track)result.Tracks++;
       }
       if(rollback)File.WriteAllText(Path.Combine(history.Folder,"Restored.txt"),backup);
       else File.WriteAllText(Path.Combine(backup,"Complete.txt"),"Removed");
       return result;
    }catch{
       bool ok=true;done.Reverse();
       foreach(var item in done)try{
          if(item.Hash==null)File.Delete(item.Dest);else File.Copy(item.Copy,item.Dest,true);
       }catch{ok=false;}
       if(!ok)throw new IOException("Rollback needs attention. Safety copies are in "+backup);
       throw;
    }finally{
       foreach(var item in plan)try{if(item.Stage!=null&&File.Exists(item.Stage))File.Delete(item.Stage);}catch{}
    }
 }
}
