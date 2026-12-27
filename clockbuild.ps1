$net="$env:windir\Microsoft.NET\Framework64\v4.0.30319"
$meta="$env:windir\System32\WinMetadata"
& "$net\csc.exe" /nologo /target:exe /out:LibertyAirClock.exe /r:"$net\System.Runtime.dll" /r:"$net\System.Runtime.WindowsRuntime.dll" /r:"$meta\Windows.Foundation.winmd" /r:"$meta\Windows.Media.winmd" /r:System.Security.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll ReleaseInfo.cs Clock.cs CustomPlayer.cs PlayerPicker.cs
if($LASTEXITCODE){throw 'Clock build failed'}
