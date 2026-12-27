using System;
using System.IO.MemoryMappedFiles;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.Threading;
using System.Runtime.InteropServices;
using System.Text;
[assembly:System.Reflection.AssemblyTitle("Liberty Air Screen")]
class Screen {
 static string Field(MemoryMappedViewAccessor m,int off){
    var b=new byte[192];m.ReadArray(off,b,0,192);
    return Encoding.Unicode.GetString(b).Split('\0')[0];
 }
 static void Loop(MemoryMappedViewAccessor m,Process host){
    var data=new byte[2048*768*4];int last=0;
    while(!host.HasExited){
        int seq=m.ReadInt32(0);
        if(seq==0 || seq==last || (seq&1)!=0){Thread.Sleep(16);continue;}
        Thread.MemoryBarrier();
        string station=Field(m,32),artist=Field(m,224),song=Field(m,416);
        int width,opacity=m.ReadInt32(12),tier=m.ReadInt32(16);
        bool still=m.ReadInt32(20)!=0;
        Thread.MemoryBarrier();if(seq!=m.ReadInt32(0))continue;
        Stereo.Tier=tier>=0 && tier<=2?tier:1;Stereo.Still=still;
        Stereo.Opacity=opacity>=30 && opacity<=100?opacity:70;
        using(var bmp=Stereo.Atlas(station,artist,song,out width)){
            var lockData=bmp.LockBits(new Rectangle(0,0,2048,768),ImageLockMode.ReadOnly,PixelFormat.Format32bppPArgb);
            try{Marshal.Copy(lockData.Scan0,data,0,data.Length);}finally{bmp.UnlockBits(lockData);}
        }
        if(seq!=m.ReadInt32(0))continue;
        m.Write(4,0);Thread.MemoryBarrier();
        m.WriteArray(1024,data,0,data.Length);m.Write(8,width);
        Thread.MemoryBarrier();m.Write(4,seq);last=seq;
    }
 }
 static int Main(string[] args){
    try{
        if(args.Length==1 && args[0]=="--test"){
            string[] names={"The Beat","The Classics","The Vibe","Jazz Nation Radio","Liberty Rock Radio","Massive B Soundsystem","LIBERTY AIR","Integrity 2.0","K109 The Studio","Tuff Gong Radio"};
            string[] values={"102.7","104.1","98.8","108.5","97.8","96.9","103.5","","",""};
            for(int i=0;i<names.Length;i++){
                string name=names[i]+(i<6?" "+values[i]:"");
                if(Stereo.Frequency(ref name)!=values[i] || name!=names[i])return 1;
            }
            for(int tier=0;tier<3;tier++){
                Stereo.Tier=tier;
                int width;
                using(var sheet=Stereo.Atlas("LIBERTY AIR","Daft Punk","Digital Love",out width)){
                    if(sheet.Width!=2048 || width<450 || width>1700)return 2;
                }
                using(var sheet=Stereo.Atlas("Liberty City Hardcore","A\u017euolas","Music \u2013 \u65e5\u672c",out width)){
                    if(width<=0 || width>10240)return 3;
                }
            }
            Console.WriteLine("PASS 6 station frequencies, custom Liberty Air dial and unnumbered labels");
            return 0;
        }
        using(var host=Process.GetProcessById(int.Parse(args[0])))
        using(var map=MemoryMappedFile.OpenExisting("Local\\LibertyAirScreen_"+host.Id))
        using(var view=map.CreateViewAccessor())Loop(view,host);
        return 0;
    }catch(Exception e){return e.HResult;}
 }
}
