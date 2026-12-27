param([switch]$TestsOnly,[switch]$Preview)
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$net="$env:windir/Microsoft.NET/Framework64/v4.0.30319"
$wpf="$net/WPF"
$parts=@('LibertyAir2.asi','LibertyAir2.ini','LibertyAirClock.exe','LibertyAirRoute.exe','LibertyAirScreen.exe','LibertyAirSeed.bin','Silence')
Compress-Archive -LiteralPath $parts -DestinationPath payload.zip -Force
$refs=@('System.Security','System.IO.Compression','System.Xml','System.Core','System.Windows.Forms','System.Xaml') | ForEach-Object {"/r:$net\$_.dll"}
$refs+=@('PresentationCore','PresentationFramework','WindowsBase') | ForEach-Object {"/r:$wpf\$_.dll"}
& "$net/csc.exe" /nologo /codepage:65001 /target:exe /platform:x64 /resource:payload.zip,payload @refs /out:Verify.exe ReleaseInfo.cs Audio.cs CustomPlayer.cs Install.cs Removal.cs Known.cs Verify.cs
if($LASTEXITCODE){throw 'Verification build failed'}
if($TestsOnly){return}
& "$net/csc.exe" /nologo /codepage:65001 /target:winexe /platform:x64 /optimize+ /win32manifest:setup.manifest /resource:payload.zip,payload /resource:Setup.xaml,window /resource:minhook-1.3.4\LICENSE.txt,license @refs /out:LibertyAirSetup.exe ReleaseInfo.cs Audio.cs CustomPlayer.cs Install.cs Removal.cs Known.cs Setup.cs
if($LASTEXITCODE){throw 'Installer build failed'}

if($Preview){
& "$net/csc.exe" /nologo /codepage:65001 /target:exe /define:PREVIEW /platform:x64 /optimize+ /win32manifest:setup.manifest /resource:payload.zip,payload /resource:Setup.xaml,window /resource:minhook-1.3.4\LICENSE.txt,license @refs /out:Preview.exe ReleaseInfo.cs Audio.cs CustomPlayer.cs Install.cs Removal.cs Known.cs Setup.cs
if($LASTEXITCODE){throw "Preview failed"}
./Preview.exe
if($LASTEXITCODE){throw "WPF preview failed"}
}
