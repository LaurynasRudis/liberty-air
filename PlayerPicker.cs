using System;
using System.IO;
using System.Threading;
using System.Diagnostics;
using System.Windows.Forms;
using System.Runtime.InteropServices;

// A separate instance of the clock helper owns the Windows dialog. Neither
// the game menu nor the running media session has to wait on a modal UI.
static class PlayerPicker {
 [DllImport("user32.dll")]static extern bool SetForegroundWindow(IntPtr window);
 [DllImport("user32.dll")]static extern bool IsIconic(IntPtr window);
 [DllImport("user32.dll")]static extern bool ShowWindowAsync(IntPtr window,int show);
 static int Pick(Process host){
    string ini=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"LibertyAir2.ini");
    using(var owner=new Form{Text="Liberty Air",Width=1,Height=1,Opacity=0,StartPosition=FormStartPosition.CenterScreen,
                             FormBorderStyle=FormBorderStyle.None,ShowInTaskbar=true,TopMost=true})
    using(var dialog=new OpenFileDialog{Title="Liberty Air - Choose a trusted music player",Filter="Desktop applications (*.exe)|*.exe",
                                       CheckFileExists=true,RestoreDirectory=true,Multiselect=false}){
       owner.Show();owner.Activate();
       string old=CustomPlayer.Read(ini);
       if(old!="")dialog.InitialDirectory=Path.GetDirectoryName(old);
       while(!host.HasExited){
          if(dialog.ShowDialog(owner)!=DialogResult.OK || host.HasExited)return 1;
          string file=dialog.FileName;
          if(!CustomPlayer.Valid(file) || String.Equals(Path.GetFileName(file),"GTAIV.exe",StringComparison.OrdinalIgnoreCase) ||
             String.Equals(Path.GetDirectoryName(file),Path.GetDirectoryName(ini),StringComparison.OrdinalIgnoreCase)){
             MessageBox.Show(owner,"Choose the local .exe that plays music. Game and plug-in files cannot be used.",
                "Liberty Air",MessageBoxButtons.OK,MessageBoxIcon.Warning);
             continue;
          }
          var answer=MessageBox.Show(owner,"Open this player automatically with GTA IV?\n\n"+file+
             "\n\nYes opens it when the silent output is ready.\nNo lets you open it yourself.\nCancel keeps your current settings.",
             "Liberty Air - Music app",MessageBoxButtons.YesNoCancel,MessageBoxIcon.Question,
             CustomPlayer.AutoOpen(ini,file)?MessageBoxDefaultButton.Button1:MessageBoxDefaultButton.Button2);
          if(answer==DialogResult.Cancel || host.HasExited)return 1;
          try{
             CustomPlayer.SaveChoice(ini,file,answer==DialogResult.Yes);
             return 0;
          }catch(Exception e){
             MessageBox.Show(owner,e.Message,"Liberty Air - Unable to save player",MessageBoxButtons.OK,MessageBoxIcon.Warning);
             return 2;
          }
       }
       return 1;
    }
 }
 public static int Run(string id){
    int pid;if(!Int32.TryParse(id,out pid))return 2;
    using(var host=Process.GetProcessById(pid)){
       if(!String.Equals(host.ProcessName,"GTAIV",StringComparison.OrdinalIgnoreCase))return 2;
       int result=2;
       var thread=new Thread(new ThreadStart(delegate{
          try{result=Pick(host);}catch(Exception){result=2;}
       }));
       thread.SetApartmentState(ApartmentState.STA);
       thread.IsBackground=true;thread.Start();
       while(!thread.Join(300))if(host.HasExited)return 1;
       if(!host.HasExited){
           IntPtr hwnd=host.MainWindowHandle;
           if(hwnd!=IntPtr.Zero){
              if(IsIconic(hwnd))ShowWindowAsync(hwnd,9);
              SetForegroundWindow(hwnd);
           }
       }
       return result;
    }
 }
}
