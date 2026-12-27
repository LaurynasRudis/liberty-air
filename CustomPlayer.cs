using System;
using System.IO;
using System.Text;
using System.Runtime.InteropServices;
using System.Security.Cryptography;

static class CustomPlayer {
 public const int Id=8;
 // Keep the user's choice portable between the helpers on this PC only.
 [DllImport("kernel32",CharSet=CharSet.Unicode)]
 static extern int GetPrivateProfileString(string section,string key,string def,StringBuilder data,int length,string path);
 public static bool Valid(string path){
    try{
       if(String.IsNullOrEmpty(path)||path.Length>=260||path.Length<8||path[1]!=':'||path[2]!='\\'||
          path.IndexOf(':',2)>=0||!path.EndsWith(".exe",StringComparison.OrdinalIgnoreCase)||
          Path.GetFullPath(path)!=path||!File.Exists(path)||
          (File.GetAttributes(path)&FileAttributes.ReparsePoint)!=0)return false;
       if(new DriveInfo(path.Substring(0,3)).DriveType!=DriveType.Fixed)return false;
       using(var f=new BinaryReader(File.Open(path,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete))){
          if(f.BaseStream.Length<64 || f.ReadUInt16()!=0x5a4d)return false;
          f.BaseStream.Position=60;int offset=f.ReadInt32();
          if(offset<64||offset>f.BaseStream.Length-24)return false;
          f.BaseStream.Position=offset;
          if(f.ReadUInt32()!=0x4550)return false;
          f.BaseStream.Position=offset+22;
          return (f.ReadUInt16()&0x2002)==2;
       }
    }catch(Exception){return false;}
 }
 public static string Encode(string path){
    if(!Valid(path))throw new IOException("Choose a local desktop player executable.");
    return Convert.ToBase64String(ProtectedData.Protect(Encoding.Unicode.GetBytes("LA1|"+path),null,DataProtectionScope.CurrentUser));
 }
 public static string Read(string ini){
    var buf=new StringBuilder(2048);
    if(GetPrivateProfileString("Radio","CustomPlayer","",buf,buf.Capacity,ini)==0)return "";
    try{
       var data=ProtectedData.Unprotect(Convert.FromBase64String(buf.ToString()),null,DataProtectionScope.CurrentUser);
       string text=Encoding.Unicode.GetString(data);
       return text.StartsWith("LA1|",StringComparison.Ordinal)&&Valid(text.Substring(4))?text.Substring(4):"";
    }catch(FormatException){}catch(CryptographicException){}
    return "";
 }
 [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]
 static extern bool WritePrivateProfileString(string section,string key,string value,string path);
 static string Get(string ini,string key){
    var buf=new StringBuilder(2048);
    GetPrivateProfileString("Radio",key,"",buf,buf.Capacity,ini);
    return buf.ToString();
 }
 public static bool AutoOpen(string ini,string path){
    return String.Equals(Read(ini),path,StringComparison.OrdinalIgnoreCase)&&Get(ini,"OpenCustomApp")=="1";
 }
 static void Put(string ini,string key,string value){
    if(!WritePrivateProfileString("Radio",key,value,ini)||Get(ini,key)!=value)
       throw new IOException("Unable to save the music app setting.");
 }
 // Commit the three related settings together. A cancelled dialog writes nothing.
 public static bool SaveChoice(string ini,string exe,bool? auto){
    if(!auto.HasValue)return false;
    string blob=Encode(exe);
    if((File.GetAttributes(ini)&(FileAttributes.ReparsePoint|FileAttributes.ReadOnly))!=0)
       throw new IOException("The Liberty Air settings file must be writable and local.");
    string stage=ini+"."+Guid.NewGuid().ToString("N")+".tmp";
    try{
       File.Copy(ini,stage);
       Put(stage,"CustomPlayer",blob);
       Put(stage,"OpenCustomApp",auto.Value?"1":"0");
       Put(stage,"MusicApp",Id.ToString());
       if(Read(stage)!=exe)throw new IOException("Unable to verify the selected player.");
       File.Replace(stage,ini,null);
       return true;
    }finally{if(File.Exists(stage))File.Delete(stage);}
 }
}
