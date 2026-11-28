# Fun Billiards

[简体中文](README_CN.md)

**Early development · 0.16.1**

Fun Billiards is a JUCE instrument that turns billiard collisions into percussion, fills, and loops. Build a pattern in Step Lane, shoot a rack in Free Table, or play a six-ball round in Club Game. Production takes can be auditioned in the plug-in and dragged into a DAW as stereo WAV files.

## Quick start

1. Build the plug-in and load it on a MIDI track, or launch the standalone app. See [Build from source](#build-from-source).
2. In **Step Lane**, choose a factory preset or select **Init Preset** to start with a blank 16-step grid. Click play to loop the pattern.
3. Select a ball to edit its material, sound bank, pitch, volume, or pan. You can hear changes while the loop is playing.
4. Click **Save Take** to put one pass in the **Take Tray**. Use the play icon to audition it, then drag **Drag WAV** to an audio track or clip slot.

## Step Lane

Choose an 8- or 16-step grid with 1/8, 1/16, or 1/32 note divisions. A 16-step grid at 1/16 spans one bar in 4/4. **Swing** runs from 50% to 75% and delays the second step of each pair.

- Click an empty step to place a ball or click an existing ball to select it. Shift-click applies the currently selected material. Right-click clears a step. **Clear** applies to the visible grid. Steps 9–16 are retained when you switch to 8 steps.
- **Semitones** ranges from −48 to +48. **Volume** ranges from −36 to +6 dB. Drag a ball up or down to adjust its level. Ball size reflects volume.
- **Pan** ranges from L100 to R100. Left-panned balls sit above the grid line and right-panned balls sit below it. Double-click the Pan slider to center it.
- Use the selected ball’s **Bank** menu to pick **Rack**, **Material**, **Synth**, **Texture**, or **Hybrid**. **Rack** uses the Sample Rack’s current bank and any custom sample assigned to that material. An explicit bank uses its built-in voice for that ball. Two Glass steps can therefore use different sound banks in the same loop.
- Use the pattern dice to roll rhythm and material together, material alone, or rhythm alone. The lock icon and Option/Alt-click protect individual steps, including rests. **Undo Roll** restores the previous pattern.
- The left and right arrows beside **Break** rotate the Step Lane by one step. Balls, their settings, step FX, locks, and the Break move together. The drum grid plays its original steps. A Break that crosses Step 01 continues across the seam.

With **Sync** on and the host playing, the loop starts on the next quarter-note beat. With the host stopped, playback starts immediately. Turn Sync off to set **Manual BPM**. Changes to the pattern, mix, and manual tempo update the running loop at its current beat. Click a numeric field to type a value.

### Drum Rack

Open **02 / Controls → Drums** for **Kick**, **Snare**, **Hat**, and **Perc**. The drum rows share Step Lane’s grid, tempo, and swing, and multiple rows can play on the same step. Left-click toggles a hit, left-drag writes hits across the grid, and right-drag erases them.

Use **M / S** to mute or solo the full Balls and Drums groups, each drum row, or each ball material. Multiple solos can be active, and mute takes precedence. **Save Take** captures the resulting stereo mix.

### FX

Open **02 / Controls → FX**. Choose **Global** for the default effects or select a numbered step to override them. Each step can combine Stutter, Reverse, Bit Crush, and Ring Mod with its own Wet Mix and Reverse Timing. **Use Global** restores inheritance and **Dry** bypasses the step’s effects. Repeat count, division, crush depth, and ring frequency are shared.

The FX dice can randomize Global settings, one step, or **All occupied steps**. In the last two scopes, clicking a ball selects its step in the FX menu. Open **03 / Sample Rack** to show the rack below the controls. The FX panel scrolls in this compact layout.

### Break clips

Open the right-hand **Break** tab and choose **Random rack** or a recording from the **Take Tray**. **Start** and **Through** define an inclusive range. A clip set to Step 04 through Step 08 starts on step 4 and cuts off before step 9. It replaces the balls in that range while the drum pattern continues.

- Drag the middle of the pink range to move the whole clip. Drag either edge to resize it. The Start and Through menus update as you drag.
- Click the pink range to select the Break and open its settings in **02**. Edit its **Volume** and **Pan** below the grid in section **01**. Click a ball to switch the mixer back to that ball.
- Drag inside the **Source Slice** selection to move it along the waveform at the same length. Drag its handles or adjust **In / Out** to trim it. **Speed** ranges from 0.25× to 4× and changes pitch with playback rate. **Reverse** plays the selected slice backward.
- The Break dice randomize the source slice, speed, and direction. Click the left-hand **Break** button to open the controls and toggle the clip. While it is muted, the underlying balls play again. Enable it to restore the configured clip.
- The range, source edits, and selected Take audio are saved with the project and user presets. **After Hours Relay** uses steps 9–12 and **Orbit Handoff** uses steps 10–13 before returning to their ball patterns.
- A random rack is generated the first time its Break needs audio. Play reuses the generated stereo source, which is embedded in the project and user presets. The circular arrow beside **Random rack** regenerates only the source audio so the range, slice, speed, and mix settings still apply.
- Use the play icon beside the Break source to audition the processed clip from its onset, including its grid duration, slice, speed, reverse, and mix. Slice, speed, reverse, volume, and pan edits take effect during audition. Click again to stop. A running Step Lane continues in the background and becomes audible again after the preview.
- Rotating a legacy **Full shot** converts its visible Break range into a bounded clip so it fits the loop.

### Presets

The preset menu contains **54 factory presets** across Original Fills, More Fills, and Drum Grooves. The drum grooves use three kits named Velvet 808, Dust Room, and Chrome Lab. Use the paired arrows next to the menu to browse factory presets. A preset can replace a running pattern at its current beat.

Choose **Init Preset** for a blank 16-step ball and drum grid with reset effects and mix controls. It uses your current BPM, Sync setting, and imported samples. Click the save icon to the left of the preset menu to save a `.fbpreset` with the current pattern, effects, mixing, and custom audio. Choose **Open preset file** to load it again.

## Free Table and Club Game

**Free Table** turns a pool shot into a take. In **Gameplay → Shot**, aim with the mouse, pull back for power, and release to shoot. You can also set Angle and Force on the right and use play. **Gameplay → Table** switches between **Moving Balls** and **Fixed Targets**. Fixed targets can be dragged and set to **Solid** or **Pass Through**. The latter triggers a sound as the cue ball enters the target.

Use **Power Break** to shoot a fresh rack. **Effects → Impact** controls the collision sound, with Mix, AM, Ring, and FM available for ball-to-ball hits. **Effects → Glitch** applies the four impact-triggered effects. **Effects → Fill** can shape a pickup into a downbeat, and **Gameplay → Pockets** lets you call a pocket for a Cut, Ring, or Suck ending.

**Club Game** is a six-ball challenge. Aim by moving the mouse, pull back and release, or press **Shoot**. Consecutive pots increase the score, and a scratch costs 50 points. **New Rack** starts another round. Game audio plays in the plug-in rather than creating production takes.

## Samples and WAV export

The Sample Rack has five materials with original Material, Synth, and Texture voices. **Hybrid** preserves the material attack and blends in an electronic tail. Rows in the Sample Rack and Drum Rack have audition, load, and restore controls. You can drop WAV, AIFF, FLAC, OGG, or MP3 files onto a row, including from a DAW that provides the underlying file. Each row uses up to the first three seconds of mono or stereo audio. Imported samples are embedded in the project and user preset.

The **Take Tray** holds session recordings as 24-bit stereo WAVs. **Keep Grid Start** retains leading rests. **Trim to First Sound** removes the leading silence while retaining the start of the audible event. Use the arrows to page through recordings, the play icon to audition them, and **Drag WAV** to move one into your session. In Ableton Live, **Collect All and Save** can keep the imported WAV with the project.

## Build from source

Use Git, CMake 3.22 or later, and a C++17 toolchain. The default build fetches JUCE 8.0.8. You can also point the build at a local JUCE checkout.

### macOS

Install the Xcode Command Line Tools and run the build script from the repository root.

```sh
bash ./build-macos.command
```

The script builds AU, VST3, and Standalone for the local architecture. To use a local JUCE checkout or install the plug-ins for the current user, run these commands as needed.

```sh
RICOCHET_JUCE_PATH=/path/to/JUCE bash ./build-macos.command
bash ./build-macos.command --install
```

The installer checks the user and system plug-in folders for existing copies. If you are upgrading from Fun Billiards or the earlier **Ricochet Fill** name, close the DAW and move older copies outside its scan paths before installing. The plug-in identifiers are shared with Ricochet Fill. Rescan the AU or VST3 folder in your DAW after installation.

### Linux and Windows

CMake defines VST3 and Standalone targets on both platforms. Linux builds require the ALSA, FreeType, fontconfig, and X11 development libraries.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Add `-DRICOCHET_JUCE_PATH=/path/to/JUCE` when configuring to use a local checkout. Build products are under `RicochetFill_artefacts` in the build directory. Configure with `-DRICOCHET_INTEGRATION_TESTS=ON` and build the `ricochet_smoke` target to run the processor and editor checks in a graphical session.
