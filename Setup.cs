using System;
using System.IO;
using System.Reflection;
using System.Linq;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Markup;
using System.Windows.Media.Imaging;
using System.Diagnostics;
using System.Threading;
[assembly:AssemblyTitle("Liberty Air Radio Setup")]
[assembly:AssemblyVersion("4.2.0.0")]
class Setup {
 Window w;
 TextBox folder;
 TextBlock status,hint,feedback,outputStatus,pledge;
 Button commit;
 ComboBox player,outputs;
 CheckBox launch,confirm;
 RadioButton manual,cable;
 List<Output> devices=new List<Output>();
 string audioError="",gameError="",selectedFolder="",backup="";
 bool finished,loaded,updating;
 static readonly Brush Green=new SolidColorBrush(Color.FromRgb(140,224,182)),Red=new SolidColorBrush(Color.FromRgb(255,144,135)),Soft=new SolidColorBrush(Color.FromRgb(191,197,206));
 T Get<T>(string id) where T:class{return (T)w.FindName(id);}
 static void Open(string target){
   try{Process.Start(new ProcessStartInfo(target){UseShellExecute=true});}
   catch(Exception ex){MessageBox.Show(ex.Message,"Liberty Air");}
 }
 string customPath="";
 bool customLaunch,presetLaunch=true,wasCustom;
 int PlayerId { get {return Array.IndexOf(Install.Players,player.SelectedItem as string);} }
 bool Custom { get {return PlayerId==CustomPlayer.Id;} }
 void PlayerChanged(){
    if(player.SelectedIndex<0)return;
    if(Custom!=wasCustom){
       if(wasCustom)customLaunch=launch.IsChecked==true;else presetLaunch=launch.IsChecked==true;
       launch.IsChecked=Custom?customLaunch:presetLaunch;
       wasCustom=Custom;
    }
    Get<StackPanel>("CustomPlayerBox").Visibility=Custom?Visibility.Visible:Visibility.Collapsed;
    var file=Get<TextBlock>("PlayerFile");
    file.Text=customPath==""?"Choose your desktop music player":customPath;
    file.ToolTip=customPath;
    Update();
 }
 void PickPlayer(){
    var picker=new Microsoft.Win32.OpenFileDialog{Title="Choose a trusted desktop music player",Filter="Desktop applications|*.exe",CheckFileExists=true};
    if(picker.ShowDialog(w)!=true)return;
    if(!CustomPlayer.Valid(picker.FileName)){
       MessageBox.Show(w,"Select a local application on a fixed drive.","Cannot use this file");return;
    }
    if(customPath!=picker.FileName)launch.IsChecked=customLaunch=false;
    customPath=picker.FileName;PlayerChanged();
 }
 bool Manual { get {return manual.IsChecked==true;} }
 Output Selected { get {return Manual?outputs.SelectedItem as Output:devices.FirstOrDefault(x=>x.Cable&&x.Valid);} }
 void DetectFolder(){
   string source;
   var path=Install.DetectGame(out source);
   if(path.Length>0)folder.Text=path;
   CheckGame();
   var note=Get<TextBlock>("Discovery");
   note.Foreground=path.Length>0?Green:Soft;
   note.Text=path.Length>0?"Detected via "+source:"No game found. Browse for GTAIV.exe.";
 }
 void CheckGame(){
   gameError="";string path="";
   try{path=Install.Normalize(folder.Text);gameError=Install.CheckGame(path);}
   catch(Exception ex){gameError=ex.Message;}
   Get<Button>("Manage").Visibility=Install.Installed(path)?Visibility.Visible:Visibility.Collapsed;
   bool fusion=Install.Fusion(path);
   status.Text=gameError!=""?gameError:fusion?"GTA IV 1.2.0.59     /     ASI Loader and FusionFix detected":"ASI loader detected. Using GTA IV’s original Audio menu. FusionFix is optional.";

   status.Foreground=gameError!=""?Red:fusion?Green:Soft;
   if(gameError==""&&selectedFolder!=path){
      selectedFolder=path;
      var ini=Install.Ini(path);
      int app;if(!Int32.TryParse(Install.Read(ini,"MusicApp","0"),out app)||app<0||app>=Install.Players.Length)app=0;
      customPath=CustomPlayer.Read(ini);
      customLaunch=customPath!=""&&Install.Read(ini,"OpenCustomApp","0")=="1";
      presetLaunch=Install.Read(ini,"OpenMusicApp",Install.Read(ini,"OpenSpotify","1"))=="1";
      wasCustom=app==CustomPlayer.Id;
      launch.IsChecked=wasCustom?customLaunch:presetLaunch;
      player.ItemsSource=Install.PlayerChoices(app);
      player.SelectedItem=Install.Players[app];PlayerChanged();
      if(Install.Read(ini,"OutputMode","0")=="1"){
         manual.IsChecked=true;
         string id=Install.Read(ini,"OutputDeviceId","");
         outputs.SelectedItem=devices.FirstOrDefault(x=>x.Id==id&&x.Valid&&!x.Cable);
      }else cable.IsChecked=true;
      confirm.IsChecked=false;
   }
   Update();
 }
 void Refresh(){
   audioError="";
   try{devices=Audio.Read();}
   catch(Exception){devices.Clear();audioError="Windows audio is unavailable. Check your default output and refresh.";}
   Bind();
 }
 void Bind(){
   updating=true;
   confirm.IsChecked=false;outputs.SelectedIndex=-1;
   outputs.ItemsSource=devices.Where(o=>!o.Cable).OrderByDescending(o=>o.Valid).ToArray();
   updating=false;Update();
 }
 void Update(){
   if(!loaded||updating||finished||managing)return;
   var d=Selected;
   bool ok=d!=null&&d.Valid;
   bool ready=ok&&(!Manual||confirm.IsChecked==true);
   Get<StackPanel>("Automatic").Visibility=Manual?Visibility.Collapsed:Visibility.Visible;
   Get<StackPanel>("Custom").Visibility=Manual?Visibility.Visible:Visibility.Collapsed;
   outputStatus.Text=ok&&!Manual?"Ready    /    "+d.Name:devices.Any(x=>x.Cable)?
       "VB-CABLE is busy or a default. Check Windows Sound and refresh.":
       "VB-CABLE missing. Install it separately, restart Windows and refresh.";
   outputStatus.Foreground=ok&&!Manual?Green:Red;
   confirm.IsEnabled=ok;
   hint.Text=outputs.Items.Cast<Output>().Any(x=>x.Valid)?"Only choose an empty jack or disconnected output. Windows cannot verify physical silence.":"No unused playback output detected. Use VB-CABLE or refresh devices.";
   pledge.Text=ok?"I confirm nothing can play sound from "+d.Name+".":"Select an unused output to confirm it is silent.";
   commit.IsEnabled=(!Custom||customPath!="")&&ready&&gameError==""&&PlayerId>=0;
   commit.Content=gameError==""&&File.Exists(Install.Ini(selectedFolder))?"Update Liberty Air":"Install Liberty Air";
   string issue=gameError!=""?"Check the game folder above.":Custom&&customPath==""?"Choose the player’s .exe file.":audioError!=""?audioError:!ready?(Manual?"Choose and confirm a silent output.":"A silent output is required."):"";
   feedback.Text=issue==""?"Backs up existing files and installs the radio and five silent tracks.":issue;
   feedback.Foreground=issue==""?Soft:Red;
 }
 bool managing;
 string removeDir="",previous="";
 void ShowRemoval(string path,string snapshot){
    managing=true;removeDir=path;previous=snapshot;
    Get<StackPanel>("Form").Visibility=Visibility.Collapsed;
    Get<StackPanel>("Removal").Visibility=Visibility.Visible;
    Get<TextBlock>("Location").Text=path;
    Get<Button>("Manage").Content="Back";
    Get<RadioButton>("Full").IsChecked=true;
    Get<RadioButton>("Restore").IsEnabled=previous!="";
    Get<TextBlock>("RestoreInfo").Text=previous==""?
       "No complete earlier setup backup was found for this installation.":
       "Keep Liberty Air installed. Restore the plug-in and preferences saved before your last update on "+
       Directory.GetCreationTime(previous).ToString("g")+".";
    Get<ScrollViewer>("Scroll").ScrollToTop();RemovalChoice();
 }
 void RemovalChoice(){
    bool restore=Get<RadioButton>("Restore").IsChecked==true;
    commit.Content=restore?"Restore backup":"Uninstall";
    commit.IsEnabled=!restore||previous!="";
    feedback.Foreground=Soft;
    feedback.Text=restore?"The previous radio will become active again.":"A safety copy will be saved before removal.";
 }
 void Manage(){
    if(managing){
       managing=false;Get<StackPanel>("Removal").Visibility=Visibility.Collapsed;
       Get<StackPanel>("Form").Visibility=Visibility.Visible;
       Get<Button>("Manage").Content="Uninstall…";CheckGame();return;
    }
    try{
       string game=Install.Normalize(folder.Text);
       if(!Install.Installed(game))throw new IOException("No Liberty Air installation found in this folder.");
       ShowRemoval(game,Install.RestoreAvailable(game));
    }catch(Exception e){MessageBox.Show(w,e.Message,"Cannot open maintenance");}
 }
 void Remove(){
    bool undo=Get<RadioButton>("Restore").IsChecked==true;
    string msg=undo?"Replace the current Liberty Air plug-in and settings with the previous backup?":
       "Uninstall Liberty Air and remove its matching silent tracks? A safety copy will be kept.";
    if(MessageBox.Show(w,msg+"\n\n"+removeDir,undo?"Restore Liberty Air":"Uninstall Liberty Air",
       MessageBoxButton.YesNo,MessageBoxImage.Warning,MessageBoxResult.No)!=MessageBoxResult.Yes)return;
    try{
       var result=Install.Remove(removeDir,undo?previous:"");
       finished=true;backup=result.Backup;Get<Button>("Manage").Visibility=Visibility.Collapsed;
       Get<StackPanel>("Removal").Visibility=Visibility.Collapsed;Get<Button>("Manage").Visibility=Visibility.Collapsed;
       Get<StackPanel>("Success").Visibility=Visibility.Visible;
       Get<TextBlock>("Heading").Text=undo?"Previous installation restored":"Liberty Air uninstalled";
       Get<TextBlock>("Receipt").Text=(undo?"Your previous plug-in and settings are back in place.":
            "Removed "+result.Tracks+" matching silent tracks. If they still appear in the station list, run a Complete Scan in GTA IV’s Audio menu.")+
            "\n\nYour other mods, personal music and Windows playback defaults were left alone.\n\nSafety copy\n"+backup;
       feedback.Text="Maintenance complete.";feedback.Foreground=Green;commit.Content="Done";commit.IsEnabled=true;
    }catch(Exception ex){MessageBox.Show(w,ex.Message,"Maintenance stopped",MessageBoxButton.OK,MessageBoxImage.Warning);}
 }
 void Commit(){
   if(finished){w.Close();return;}
   if(!commit.IsEnabled)return;
   if(managing){Remove();return;}
   Output d=Selected;
   if(d==null)return;
   if(Manual&&MessageBox.Show(w,"MUSIC WILL BE SENT TO THIS OUTPUT\n\n"+d.Name+
       "\n\nConnected speakers, headphones, monitors or receivers could play your music at their own volume, even while the game radio is off. Leave this output empty throughout gameplay.\n\nUse this device?",
       "Confirm silent output",MessageBoxButton.YesNo,MessageBoxImage.Warning,MessageBoxResult.No)!=MessageBoxResult.Yes)return;
   try{
      commit.IsEnabled=false;
      var result=Install.Apply(selectedFolder,d,Manual,confirm.IsChecked==true,PlayerId,launch.IsChecked==true,customPath);
      finished=true;backup=result.Backup;Get<Button>("Manage").Visibility=Visibility.Collapsed;
      Get<StackPanel>("Form").Visibility=Visibility.Collapsed;Get<StackPanel>("Success").Visibility=Visibility.Visible;
      Get<ScrollViewer>("Scroll").ScrollToTop();
      Get<Button>("Backup").Visibility=backup==""?Visibility.Collapsed:Visibility.Visible;
      Get<TextBlock>("Receipt").Text=(result.Changes==0?"Your installation is already up to date.":"Installation verified.")+
        "\n\n"+(Custom?Path.GetFileName(customPath):player.SelectedItem)+"   /   "+d.Name+"\n"+selectedFolder+
        "\n\n"+(result.Tracks>0?"Run a Complete Scan in GTA IV’s Audio menu once.":"If you have never scanned these tracks, run a Complete Scan in Audio.")+
        " Select Radio mode and tune to Independence FM. You can change the music app anytime after installation in Options → Audio → Music App, or by rerunning setup."+
        (Manual?"\n\nKeep the selected output disconnected every time you play.":"")+
        (backup.Length==0?"":"\n\nBackup\n"+backup);
      feedback.Text="Windows default playback is unchanged.";feedback.Foreground=Green;
      commit.Content="Done";commit.IsEnabled=true;
   }catch(Exception ex){
      MessageBox.Show(w,ex.Message,"Installation stopped",MessageBoxButton.OK,MessageBoxImage.Warning);
      Refresh();CheckGame();
   }
 }
 Setup(bool demo){
    using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("window"))w=(Window)XamlReader.Load(s);
    w.Height=Math.Min(w.Height,SystemParameters.WorkArea.Height-12);w.Width=Math.Min(w.Width,SystemParameters.WorkArea.Width-12);
    folder=Get<TextBox>("Folder");status=Get<TextBlock>("GameStatus");hint=Get<TextBlock>("OutputHint");
    feedback=Get<TextBlock>("Feedback");outputStatus=Get<TextBlock>("CableStatus");pledge=Get<TextBlock>("Pledge");
    commit=Get<Button>("Commit");player=Get<ComboBox>("Player");outputs=Get<ComboBox>("Outputs");
    launch=Get<CheckBox>("Launch");confirm=Get<CheckBox>("Confirm");manual=Get<RadioButton>("Manual");cable=Get<RadioButton>("Cable");
    player.ItemsSource=Install.PlayerChoices(0);player.SelectedIndex=0;launch.IsChecked=true;
    folder.TextChanged+=(o,e)=>{Get<TextBlock>("Discovery").Text="";CheckGame();};
    Get<Button>("DetectGame").Click+=(o,e)=>DetectFolder();
    Get<Button>("Browse").Click+=(o,e)=>{
        var dlg=new Microsoft.Win32.OpenFileDialog{Title="Select GTAIV.exe in your GTA IV folder",Filter="Grand Theft Auto IV|GTAIV.exe"};
        if(dlg.ShowDialog(w)==true)folder.Text=Path.GetDirectoryName(dlg.FileName);
    };
    Get<Button>("Refresh").Click+=(o,e)=>{Refresh();CheckGame();};
    Get<Button>("Site").Click+=(o,e)=>Open("https://vb-audio.com/Cable/");
    Get<Button>("Backup").Click+=(o,e)=>Open(backup);
    Get<Button>("Manage").Click+=(o,e)=>Manage();
    Get<RadioButton>("Restore").Checked+=(o,e)=>RemovalChoice();
    Get<RadioButton>("Full").Checked+=(o,e)=>RemovalChoice();
    commit.Click+=(o,e)=>Commit();
    manual.Checked+=(o,e)=>{confirm.IsChecked=false;Update();};
    cable.Checked+=(o,e)=>{confirm.IsChecked=false;Update();};
    outputs.SelectionChanged+=(o,e)=>{confirm.IsChecked=false;Update();};
    confirm.Checked+=(o,e)=>Update();confirm.Unchecked+=(o,e)=>Update();
    player.SelectionChanged+=(o,e)=>PlayerChanged();
    Get<Button>("PickPlayer").Click+=(o,e)=>PickPlayer();
    loaded=true;
    if(!demo){
        Refresh();DetectFolder();
    }
 }
 static int MainUi(){
    using(var mutex=new Mutex(false,@"Local\LibertyAirSetup401")){
        try{if(!mutex.WaitOne(0)){MessageBox.Show("Liberty Air Setup is already open.");return 1;}}catch(AbandonedMutexException){}
        try {var ui=new Setup(false);ui.w.ShowDialog();return 0;}
        finally{mutex.ReleaseMutex();}
    }
 }
 [STAThread] static int Main(string[] args){
   try{
#if PREVIEW
     var ui=new Setup(true);ui.Preview();return 0;
#else
     return MainUi();
#endif
   }catch(Exception ex){
#if PREVIEW
    Console.Error.WriteLine(ex);
#else
    MessageBox.Show(ex.Message,"Liberty Air Setup");
#endif
    return 2;
   }
 }
#if PREVIEW
 void Snap(string file){
    w.ApplyTemplate();var root=(FrameworkElement)w.Content;
    var size=new Size(706,778);
    root.Measure(size);root.Arrange(new Rect(size));root.UpdateLayout();
    var bmp=new RenderTargetBitmap(706,778,96,96,PixelFormats.Pbgra32);bmp.Render(root);
    var png=new PngBitmapEncoder();png.Frames.Add(BitmapFrame.Create(bmp));
    using(var f=File.Create(file))png.Save(f);
 }
 void Preview(){
    folder.Text=@"D:\SteamLibrary\steamapps\common\Grand Theft Auto IV\GTAIV";
    Get<TextBlock>("Discovery").Text="Detected via Steam";
    gameError="";status.Foreground=Green;status.Text="GTA IV 1.2.0.59     /     ASI Loader and FusionFix detected";
    devices.Add(new Output{Name="CABLE Input (VB-Audio Virtual Cable)",Id="{0.0.0.00000000}.{12345678-2222-2222-3333-123456789012}"});
    devices.Add(new Output{Name="Digital Output (USB Audio Interface)",Id="{0.0.0.00000000}.{12345678-2222-2222-3333-123456789013}"});
    Bind();if(!commit.IsEnabled)throw new Exception("Cable not selected");
    Snap("cable.png");
    foreach(int id in new[]{0,2,9,10,1,3,CustomPlayer.Id}){
       player.SelectedItem=Install.Players[id];
       if(PlayerId!=id)throw new Exception("Music app ID mismatch");
    }
    if(commit.IsEnabled || launch.IsChecked==true)throw new Exception("Unconfigured custom player");
    customPath=@"D:\Music\My Player.exe";PlayerChanged();
    if(!commit.IsEnabled || launch.IsChecked==true)throw new Exception("Custom auto-open must be opt-in");
    Snap("custom.png");player.SelectedIndex=0;
    if(launch.IsChecked!=true)throw new Exception("Preset preference lost");
    manual.IsChecked=true;outputs.SelectedIndex=0;
    if(commit.IsEnabled)throw new Exception("Missing physical consent");
    Snap("manual.png");confirm.IsChecked=true;if(!commit.IsEnabled)throw new Exception("Manual confirmation");
    Bind();if(commit.IsEnabled||confirm.IsChecked==true)throw new Exception("Consent not reset");
    devices.Clear();cable.IsChecked=true;Bind();if(commit.IsEnabled)throw new Exception("No devices");
    Get<Button>("Manage").Visibility=Visibility.Visible;
    ShowRemoval(folder.Text,"");
    if(!commit.IsEnabled||Get<RadioButton>("Restore").IsEnabled)throw new Exception("Uninstall without audio");
    Snap("uninstall.png");
    ShowRemoval(folder.Text,Environment.CurrentDirectory);
    Get<RadioButton>("Restore").IsChecked=true;
    if(!commit.IsEnabled||commit.Content.ToString()!="Restore backup")throw new Exception("Restore action");
    Snap("restore.png");
    Console.WriteLine("PASS WPF layout, consent, refresh and missing output");
 }
#endif
}
