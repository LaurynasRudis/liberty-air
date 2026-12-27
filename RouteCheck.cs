using System;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Diagnostics;
using System.Threading;
class RouteCheck {
 static Process Start(string name,string args){
    var p=new ProcessStartInfo(Path.GetFullPath(name+".exe"),args);
    p.UseShellExecute=false;p.CreateNoWindow=true;
    return Process.Start(p);
 }
 static int Check(string args){
    using(var p=Start("LibertyAirRoute",args)){
       if(!p.WaitForExit(6000))throw new Exception("Verification timed out");
       return p.ExitCode;
    }
 }
 static int Main(string[] args){
    if(args.Length==1 && args[0]=="--host"){Thread.Sleep(4700);return 0;}
    using(var host=Start("RouteCheck","--host"))
    using(var map=MemoryMappedFile.CreateNew("Local\\LibertyAir22_"+host.Id,4096))
    using(var view=map.CreateViewAccessor()){
        for(int i=0;i<2;i++){
          if(Check("--verify "+i)!=10)throw new Exception("Expected an unrouted player");
          view.WriteArray(0,new byte[4096],0,4096);
          string cmd=host.Id+" "+i;
          using(var clock=Start("LibertyAirClock",cmd))
          using(var router=Start("LibertyAirRoute",cmd)){
            for(int j=0;j<90 && (view.ReadInt32(72)==0||view.ReadInt32(96)==0);j++)Thread.Sleep(30);
            bool ok=view.ReadInt32(72)!=0&&view.ReadInt32(96)!=0&&Check("--verify "+i)==0 &&Check("--verify "+(1-i))==10;
            if(i==0)view.Write(524,1);
            if(!router.WaitForExit(8500)||!clock.WaitForExit(7000))throw new Exception("Helper exit timeout");
            if(router.ExitCode!=0||clock.ExitCode!=0||Check("--verify "+i)!=10||view.ReadInt32(532)!=1||!ok)
               throw new Exception("Failed route check "+i+" router "+router.ExitCode+" clock "+clock.ExitCode);
            Console.WriteLine("PASS profile {0}, isolation, heartbeat, {1}, restoration",i,i==0?"app switch":"host exit");
          }
        }
    }
    return 0;
 }
}
