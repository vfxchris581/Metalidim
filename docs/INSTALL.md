# Installing Metalidim

Each download contains:

- `Metalidim.vst3`: the VST3 plugin
- `Metalidim.app` (macOS) / `Metalidim.exe` (Windows): the standalone application
- `metalidim` / `metalidim.exe`: the command-line generator (optional)

## macOS (10.15 or later, Apple Silicon and Intel)

**VST3 plugin**
1. Unzip `Metalidim-macOS.zip`.
2. Copy `Metalidim.vst3` to `~/Library/Audio/Plug-Ins/VST3/` (just for you) or `/Library/Audio/Plug-Ins/VST3/` (all users).
   In Finder: **Go → Go to Folder…** and paste the path.
3. These builds are ad-hoc signed, not notarized. macOS adds a quarantine flag to downloaded files, so remove it once in Terminal:
   ```bash
   xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/Metalidim.vst3
   ```
4. Rescan plugins in your DAW. Metalidim appears as an **instrument** under *Metalidim*.

**Standalone app**
1. Copy `Metalidim.app` to `/Applications`.
2. Remove the quarantine flag the same way: `xattr -dr com.apple.quarantine /Applications/Metalidim.app`
3. Open it. Under **Options → Audio/MIDI Settings**, pick an audio output for the preview kit and a **MIDI output** to drive a drum library. On macOS you can use the built-in *IAC Driver* (enable it in *Audio MIDI Setup*) to send into Superior Drummer 3 / SSD5 standalone or a DAW track.

## Windows 10 / 11 (64-bit)

**VST3 plugin**
1. Unzip `Metalidim-Windows.zip`.
2. Copy the whole `Metalidim.vst3` folder to `C:\Program Files\Common Files\VST3\`.
3. Rescan plugins in your DAW.

**Standalone app**
1. Copy `Metalidim.exe` anywhere, e.g. `C:\Program Files\Metalidim\`, and run it.
2. Under **Options → Audio/MIDI Settings**, choose the audio device (ASIO recommended) and a **MIDI output**. To send MIDI into another program, use a virtual MIDI cable such as loopMIDI.
3. Windows SmartScreen may warn about an unsigned app: **More info → Run anyway**.

## User files

| What | macOS | Windows |
|---|---|---|
| Custom drum maps (`.mdmap`) | `~/Library/Application Support/Metalidim/Drum Maps` | `%APPDATA%\Metalidim\Drum Maps` |
| Generation presets (`.mdmpreset`) | `~/Library/Application Support/Metalidim/Presets` | `%APPDATA%\Metalidim\Presets` |
| Projects (`.mdm`) | wherever you save them | wherever you save them |

The plugin and the standalone app share these folders, so a map or preset saved in one shows up in the other.

## Uninstall

Delete `Metalidim.vst3`, the app, and (if you want) the user-data folders above.
