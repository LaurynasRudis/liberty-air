# Build Liberty Air 1.0

Use x64 Windows 11 with the system .NET Framework 4.8, WPF, PowerShell and Zig 0.13.0. From this source directory, run `./build.ps1 -Zig 'C:\path\to\zig.exe'`. The script builds the helpers, ASI, offline tests and self-contained installer. The silent tracks, seed and MinHook source are included.

Run `./Verify.exe` alongside airtest.exe to check Steam and Rockstar folder discovery, custom player selection and launch using a local test executable, picker cancellation and live profile replacement, fresh install, repeated install, rollback, removal, settings restoration, profile change and music-file safety in a new local fixture folder. The optional `./Verify.exe --dry-run` detects game and endpoint configuration without changing playback and saves the detected standard cable ID in probe.id for local checks. It expects this development machine's supported GTA IV and VB-CABLE setup. Do not distribute that ID.

The optional `./installer-build.ps1 -Preview` rebuilds the installer and renders off-screen previews with example data. The installer uses the ordinary Windows user context. It includes a fixed payload and embedded XAML. No driver, web downloader or automatic updater is included. The user-opened VB-Audio link uses the default browser. Do not distribute the test programs or fixtures as part of the end-user ZIP.

## Menu tests

The build includes isolated tests of both menu sizes and verifies that all existing rows and the end marker survive insertion. Rolling back or removing the mod is tested in new temporary folders using Verify.exe. If local game-specific layout snapshots are present, build.ps1 also checks them. Game binaries and captured menu snapshots are intentionally excluded.

The target launcher is LibertyAirSetup.exe. The installer embeds the plug-in payload, original silent tracks and dependency notice. Keep the executable to update or uninstall later. Keep ReleaseInfo.cs, the native .rc files, native.c, Setup.xaml and setup.manifest in sync. Known.cs records the hashes of older builds. Preserve file names and shared memory identifiers for existing installations. Add hashes for each released payload to Known.cs before distributing its successor.

RouteCheck.cs is a separate manual integration test for an isolated development machine with both players paused and VB-CABLE installed. It temporarily changes per-app routes. It is never invoked by the build or the installer.
