# Worship Board
Signal chain: Gate > Comp > Swell > Light Drive > Big Drive > Amp + Cab > Modulation > Delay 1 > Delay 2 > Ambient Reverb

## Get the app (easiest: GitHub builds Windows and Mac for you)
1. Make a free account at github.com and create a new repository.
2. Choose "uploading an existing file" and drag in everything from this folder. Commit.
3. Choose "Add file > Create new file". Name it `.github/workflows/build.yml`, paste in the contents of `build.yml`, and commit.
   (Skip this if `.github` already uploaded.)
4. Open the "Actions" tab and wait for the build to turn green.
5. Open that run and download `WorshipBoard-Windows` and `WorshipBoard-Mac` under "Artifacts".

Or build on your own computer: `build-windows.bat` (Windows) or `bash build-mac.command` (Mac).

## Install
- Windows: run `Standalone\Worship Board.exe`. For a DAW, copy the `.vst3` folder to `C:\Program Files\Common Files\VST3`.
  If SmartScreen appears: More info > Run anyway.
- Mac: move the app to Applications. VST3 goes in `~/Library/Audio/Plug-Ins/VST3`, AU in `~/Library/Audio/Plug-Ins/Components`.
  The app is not notarised, so if macOS blocks it, run `xattr -cr "/Applications/Worship Board.app"` in Terminal (same for the plugins).

## First sound (standalone)
1. Guitar into the interface's instrument (Hi-Z) input. Turn monitors down.
2. Options > Audio/MIDI Settings: pick your interface. Windows: choose ASIO if listed, otherwise "Windows Audio (Low Latency Mode)".
3. Tick only the input your guitar is plugged into, and untick "Mute audio input".
4. Buffer size 64 or 128. Sample rate 48000.
5. Pick a tone from the menu at the top.

Using a real guitar amp? Turn AMP + CAB off.

## Your own tones
"Save tone" makes a `.worshiptone` file ("Show files" finds it). Send it to a friend; they press "Import".
A cab IR you load is not included in that file.

## Sharing
Built with JUCE. To give it away free, share the source folder with it under the AGPLv3 licence,
or check JUCE's free Starter licence terms at juce.com before sharing without source.
