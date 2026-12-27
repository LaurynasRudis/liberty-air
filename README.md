# Liberty Air 1.0

Liberty Air routes one desktop music player through the Independence FM slot in GTA IV Complete Edition. GTA handles the vehicle acoustics. The mod provides radio displays, media controls, volume adjustment and customizable DJ breaks. Playback and metadata support depend on the player.

To install, extract the archive to a separate folder and run **LibertyAirSetup.exe**. Keep the installer for updates and removal.

## Requirements

- GTA IV Complete Edition 1.2.0.59 on x64 Windows 11.
- A 32-bit ASI loader that loads the game’s plugins folder. Setup recognizes [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) under its supported proxy filenames. An existing compatible loader is sufficient for the plug-in. Setup checks for a recognized loader before installing.
- FusionFix is optional. Liberty Air supports the original Audio menu on this game version and the existing FusionFix path. Both main and pause menus use the same preferences. Liberty Air also tries to work with other mods that redirect the Audio menu handlers. On crowded pages, Music App gets the first available slot. A full or incompatible page stays unchanged.
- A silent playback endpoint, either standard VB-CABLE or an unused output that will remain physically silent.

**THE SELECTED OUTPUT MUST BE SILENT THROUGHOUT GAMEPLAY.**

The music app sends real audio to this output even when you turn the in-game radio off. Connected headphones, speakers, displays and receivers can play that audio at their own volume. A device can appear idle even with speakers connected. Windows cannot verify physical silence.

## Install

1. Close GTA IV and pause your music. Run LibertyAirSetup.exe from the extracted download. Setup checks Steam libraries and Rockstar Games installation records. Use **Auto-detect** to scan again or **Browse** to choose GTAIV.exe yourself. If you have multiple copies, check the selected folder.
2. Select your player and whether to open it with the game. **You can change the music app anytime after installation in GTA IV under Options → Audio → Music App.** The pause menu has the same setting.
3. Choose one silent output as described below, then select Install Liberty Air or Update Liberty Air. The installer checks again before writing, backs up existing plug-in files, preserves your other radio settings, and places five silent MP3s in the Windows Documents folder under Rockstar Games/GTA IV/User Music. It never replaces a different song with a matching name.
4. Start GTA IV. If the five tracks are new, run a Complete Scan in Audio once. Use Radio mode. Queue music in the selected desktop app on this PC and tune to the Independence FM slot. Liberty Air handles per-app routing. Leave the app on its default output and use shared audio mode.

## Music apps

The player menu starts with Spotify, Apple Music, Amazon Music, and TIDAL, followed by Windows Media Player and VLC. Choose **Custom desktop app** for another Windows player. A saved WMP Legacy, foobar2000, MusicBee, or AIMP selection stays available when upgrading. Once you save a different selection and restart, you can still choose the older player through the custom picker.

The Amazon Music and TIDAL desktop presets are experimental. If automatic launch fails, try opening the player manually or select its executable in setup. Use a desktop music app. Liberty Air routes audio by application and cannot isolate one browser tab from other audio in the same process.

## Custom desktop player

Select **Custom desktop app** and choose **Browse .exe**. Pick the trusted local executable that plays the music. You can keep it closed until you start it yourself or check **Open with GTA IV**. Automatic launch starts off for each new file. The game waits for a silent output before opening the player. It passes no extra arguments.

From the main or pause menu, go to **Options → Audio → Select App** and press **Right**. Choose the trusted player .exe in the Windows dialog. Choose **Yes** to open it automatically or **No** to start it yourself. Cancel at either step to keep your current settings. Fullscreen play may minimize while the dialog is open.

Your selection takes effect once the old player disconnects. **Music App** shows the file name without the extension. You can switch back to that player after using a preset. **Open Music App** changes its saved Auto or Manual preference independently of the presets. Changing a player requires no game restart. Setup and the in-game picker share one custom selection for this Windows account.

**Output Status** reports the silent audio route. *Waiting for app* means the selected player has not been detected, and *Routed* means Windows is sending that player to the chosen silent device. Change the device in setup. The status does not indicate whether a song is playing.

The radio display keeps the Liberty Air station name and shows artist and track metadata when available. Without a title, Always On shows ON AIR and Fade Out hides the panel.

Use shared audio mode. The router checks the full process path. Launchers, browser tabs, Store aliases, and players that use a separate executable for playback may not work. Track names, transport controls and timed breaks need compatible Windows media sessions. If the player has no matching session, start playback in the app.

## Controls

While tuned to Liberty Air, use Ctrl + Left / Right to go to the previous or next track, Ctrl + Down to play or pause and Ctrl + Plus / Minus to change music volume. On a controller, hold D-pad Down and flick the right stick left, right or down to go back, skip or play/pause.

Ctrl + Shift + F6 toggles the display. Ctrl + Shift + F7 moves it. You can also adjust the display and DJ breaks under **Options → Audio**.

## Choose a silent output

**Recommended** • [VB-CABLE by VB-Audio](https://www.vb-cable.com/) is external donationware. Contributions are welcome. If the standard CABLE Input already appears as ready, no additional driver is needed. Otherwise open [the official VB-Audio page](https://vb-audio.com/Cable/) in your browser, download and extract the standard Windows package, run VBCABLE_Setup_x64.exe as administrator, choose Install Driver and restart Windows. Run Liberty Air Setup again. Keep your regular speakers or headphones as the Windows default. Keep “Listen to this device” off for CABLE Output. Liberty Air never downloads or installs a driver.

**Unused output** • An empty playback jack can replace VB-CABLE. It must remain enabled in Windows, physically silent and unused. Default and currently busy devices cannot be selected. Confirm the named output only after checking what is connected to it. Do not select a monitor with built-in speakers. Do not connect equipment while playing. If in doubt, use VB-CABLE. Never rely on the game volume to mute this output.

## Change settings or recover

Rerun the installer with GTA IV closed to change the silent output. A physical output always needs confirmation. The mod checks the saved device ID and refuses to choose a different endpoint if it is missing. Windows may reroute sound if a device disappears, so pause your player before changing any hardware. The bridge requests a pause if it detects output loss and the player supports media controls. It cannot guarantee silence if a device is unplugged.

The helper restores the prior per-app route after a game exit or app change. If the player was closed first, open it again so the helper can finish. If routing is interrupted, check the selected app in Windows Settings → System → Sound → Volume mixer. The system default is never changed by the mod.

## Uninstall or restore

Close GTA IV and let the helper finish restoring the player's audio route. Run LibertyAirSetup.exe again. Check the game folder, then choose **Uninstall…**. No working audio output is required for removal.

- **Uninstall Liberty Air** removes recognized radio files and matching silent tracks. If the original installer recorded pre-existing tracks or a standalone preferences file, it retains those originals. A safety copy includes the settings, log and ZiT entries that were removed. Changed songs and other mods are left alone. Run a Complete Scan in the game to clear stale radio entries if needed.
- **Restore previous version and settings** brings back the complete plug-in and INI saved before the last update for this game folder. This choice keeps Liberty Air installed. It is available when setup finds a complete, verified backup. A manual installation may have no automatic rollback history.

Setup checks filenames and known release binaries. If it encounters an unfamiliar binary it stops before removing anything. The safety copies and Restore.txt live under %LOCALAPPDATA%\LibertyAir\Backups. Setup never removes ASI loaders, FusionFix, audio drivers or other mods, and it does not reset Windows defaults. It does not reverse unrelated manual changes to the game or volume mixer.

## Compatibility and support

Setup requires GTA IV Complete Edition 1.2.0.59. Earlier executables are unsupported. Playback controls were tested with Spotify. Player detection and routing were also tested with Windows Media Player. Track information, controls and DJ timing depend on the player's Windows media support.

If another menu mod conflicts, close the game and set NativeMenu=0 under [Radio] in plugins\LibertyAir2.ini. Restart GTA IV. You can still change players in setup. When reporting problems, include your game version, player, selected output and the relevant lines from plugins\LibertyAir2.log. Remove any personal information before posting.

Liberty Air includes MinHook by Tsuda Kageyu and contributors. See MinHook-LICENSE.txt in the release archive. The source tree includes the same license in minhook-1.3.4/LICENSE.txt and build instructions in BUILD.md.
