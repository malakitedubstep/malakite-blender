# Blender

A two-sample blending instrument for Ableton Live (VST3 on Windows and Mac, plus AU on Mac).
Drop a sound into **Shard A**, another into **Shard B**, play them together from MIDI and
sweep the **Blend** rail to morph between them. Built for hybrid chugs, growls, impacts and textures.

![screenshot](docs/screenshot.png)

## Controls

| Section | Control | What it does |
|---|---|---|
| Shard A / B | **Drop zone** | Drag a WAV/AIFF/FLAC/OGG/MP3 in (from Ableton's browser or your desktop), or double-click / press LOAD |
| | **Markers** | Drag the start/end flags on the waveform to trim |
| | **GAIN** | Level of that shard, -inf to +12 dB |
| | **CUT** | Turn left for a low-pass sweep, right for a high-pass sweep. Centre = off |
| | **PITCH** | Transpose, +/- 24 semitones |
| | **FINE** | Fine tune, +/- 100 cents |
| | **START / END** | Trim the sample (same as dragging the markers) |
| | **REV** | Play that shard backwards |
| | **SOLO** | Hear only that shard |
| Centre | **BLEND** | Equal-power crossfade, A to B. Double-click to centre |
| | **ATTACK / RELEASE** | Amp envelope for every note |
| | **VOLUME** | Master output |
| Top menu | **INIT** | Clears both shards and resets every knob |
| Centre | **< preset >** | Step through your presets, or click the name for a list |
| | **SAVE / LOAD** | Presets (`.mblend`). The samples are embedded, so a preset works on any computer |
| | **EXPORT** | Renders one C3 hit of the current blend to a 24-bit WAV you can drag straight into a track |

Other details:
- **C3 (MIDI 60) plays the samples at their original pitch.** 12 voices, velocity sensitive, pitch bend +/- 2 semitones.
- Every knob is automatable in Ableton (Configure, or move a knob and it shows up).
- Ableton projects save the samples inside the set, so moving or deleting the original files doesn't break anything.
- Presets live in `Documents/Malakite Blender/Presets`.
- Hover a knob to see its value, double-click to reset it. The window is resizable from the bottom-right corner.

## Getting the plugin

### Easiest: let GitHub build it for you (no tools to install)
1. Create a private repository on GitHub and upload this folder to it.
2. Open the **Actions** tab. The *Build Blender* workflow runs on every push (or press *Run workflow*).
3. When it finishes, download **MalakiteBlender-Windows** or **MalakiteBlender-macOS** from the run's Artifacts section.

### Build it yourself

You need **CMake 3.22+** and a C++ compiler. JUCE is downloaded automatically on the first build.

**Windows**
1. Install [Visual Studio 2022 Community](https://visualstudio.microsoft.com/) with the *Desktop development with C++* workload (it includes CMake).
2. Open *x64 Native Tools Command Prompt for VS 2022* in this folder and run:
   ```
   cmake -B build
   cmake --build build --config Release
   ```
3. The plugin is at `build\MalakiteBlender_artefacts\Release\VST3\Blender.vst3`.

**macOS**
1. Install Xcode (App Store), then in Terminal: `xcode-select --install` and `brew install cmake`.
2. In this folder:
   ```
   cmake -B build -G Xcode
   cmake --build build --config Release
   ```
3. Plugins are at `build/MalakiteBlender_artefacts/Release/VST3/Blender.vst3` and `.../AU/Blender.component`.

## Installing into Ableton Live

**Windows:** copy `Blender.vst3` into `C:\Program Files\Common Files\VST3\`.

**Mac:** copy `Blender.vst3` into `~/Library/Audio/Plug-Ins/VST3/` and `Blender.component` into `~/Library/Audio/Plug-Ins/Components/`.
If you downloaded the build from GitHub, macOS will block it because it isn't signed. Clear that once in Terminal:
```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Blender.vst3" ~/Library/Audio/Plug-Ins/Components/"Blender.component"
```

Then in Live: **Settings > Plug-Ins**, turn on *Use VST3 Plug-In System Folders* (and *Use Audio Units* on Mac), press **Rescan**.
It appears under **Plug-Ins > Malakite > Blender**. Drop it on a MIDI track.

## Project layout

```
CMakeLists.txt            build definition (plugin name, formats, codes)
Resources/header_blender.jpg header art (BLENDER lettering in the Malakite logo style)
Source/Parameters.h       every knob: ranges, defaults, display text
Source/SampleData.*       sample loading, waveform peaks, FLAC embedding
Source/FusionVoice.*      the sound engine (dual playback, pitch, filter, blend, envelope)
Source/PluginProcessor.*  plugin glue, state, presets, WAV export
Source/PluginEditor.*     main window, centre crystal, preset bar
Source/SlotPanel.*        shard panels, waveform view, knobs
Source/MalakiteLookAndFeel.* colours, crystal knobs, buttons, blend rail
Tests/SmokeTest.cpp       headless test (cmake -DMALAKITE_BUILD_TESTS=ON)
```

To rename the plugin, change `PRODUCT_NAME` in `CMakeLists.txt` (and `getName()` in `PluginProcessor.h`).
Keep `PLUGIN_CODE` the same if you want existing Ableton sets to keep finding it.

## Licence note

Built with [JUCE 8](https://juce.com). JUCE is free to use under its AGPLv3 licence or its
free *Starter* commercial licence (under $50k annual revenue). If you plan to sell the plugin
closed-source, check the current terms at juce.com/get-juce.
