# Installing Metalidim

Metalidim is one application for macOS and Windows: the metal drum generator plus a studio for recording, mixing and hosting VST3 plug-ins. The drum generator also comes as a **VST3 plug-in** for other DAWs. Both installers contain both.

Downloads: the **Releases** page of the repository. Builds of the latest commit are also attached to each run of the *macOS DMG* and *Windows installer* workflows under **Actions**.

## macOS 10.15 or later (Apple Silicon and Intel)

1. Open `Metalidim-<version>-macOS.dmg`.
2. Drag **Metalidim** onto **Applications**.
3. Optional, for other DAWs: drag **Metalidim.vst3** onto **VST3 Plug-Ins**. That is `/Library/Audio/Plug-Ins/VST3`, and macOS asks for your password. For just your user, copy it to `~/Library/Audio/Plug-Ins/VST3`.
4. Start Metalidim. Allow microphone access when asked: it is needed to record from your interface.
5. Builds without a Developer ID certificate are not notarized (see [SIGNING.md](SIGNING.md)). On first launch, right-click the app > **Open** > **Open**. For the plug-in, run `xattr -dr com.apple.quarantine /Library/Audio/Plug-Ins/VST3/Metalidim.vst3`.

Audio uses Core Audio. Choose the interface, sample rate and buffer size under **Audio...** in the top bar.

## Windows 10 / 11 (64-bit)

1. Run `Metalidim-<version>-Windows-Setup.exe`. Unsigned builds trigger SmartScreen: **More info > Run anyway**.
2. Choose the components:
   - **Metalidim application:** installed to `C:\Program Files\Metalidim`, with a Start menu entry.
   - **VST3 plug-in:** installed to `C:\Program Files\Common Files\VST3`.
   - **Optional:** a desktop shortcut and the `.mdaw` file association.
3. Start Metalidim and open **Audio...**. Choose **ASIO** with your interface's ASIO driver for the lowest latency, or **Windows Audio** (WASAPI) or DirectSound.

**Uninstall:** use *Settings > Apps > Metalidim* or the Start menu's *Uninstall Metalidim*. Your projects and settings are kept.

## MIDI

- **MIDI inputs** (keyboards, e-kits) are enabled in the audio settings. All inputs are enabled on the first start.
- **MIDI output:** choose it under *Options > MIDI Output*. Turn on *Send MIDI to the MIDI output* in a track's ≡ menu to drive hardware or another program.
- **Virtual cables:** on macOS, use the *IAC Driver* to reach other programs. On Windows, use a virtual cable such as loopMIDI.

## Where things are stored

| What | macOS | Windows |
|---|---|---|
| Projects (`project.mdaw` + `Audio/`) | `~/Documents/Metalidim Projects` | `Documents\Metalidim Projects` |
| Settings, audio device, plug-in list | `~/Library/Application Support/Metalidim` | `%APPDATA%\Metalidim` |
| Custom drum maps, presets | same folder, `Drum Maps` / `Presets` | same folder |

## The VST3 plug-in in other DAWs

See [DAW_GUIDE.md](DAW_GUIDE.md): Cubase, Nuendo, Studio One, Reaper, Ableton Live and FL Studio.
