# Fun Billiards

[简体中文](README_CN.md)

**Version 0.1 · Early development**

**Made by BlueWingsMusic（羽翼深蓝）**

[Download the latest release](https://github.com/jerryuhoo/fun-billiards/releases/latest)

Demo video · [YouTube](https://youtu.be/fMyk_atzV2Q) · [Bilibili](https://www.bilibili.com/video/BV1SW1NzcECF/)

Fun Billiards is a billiard-inspired instrument and step sequencer built with JUCE. Turn ball collisions into percussion, rhythm loops, and fills. Shape the timing and sound of each hit, then audition the result and drag it into your DAW as a 24-bit stereo WAV.

| Mode | What you can do |
| --- | --- |
| **Step Lane** | Program ball patterns and drums, shape individual steps, and insert editable Break clips. |
| **Free Table** | Aim and shoot at moving balls or fixed targets to create takes from physical collisions. |
| **Club Game** | Play a six-ball challenge with pocket sounds, combo scoring, and a session best. |

## Quick start

1. Build the plug-in and load it on a MIDI track, or launch the standalone app. In Live, look under **Plug-Ins → Blue Wings Music**. [Build from source](#build-from-source)
2. In **Step Lane**, choose a factory preset or select **Init Preset** to start with a blank 16-step grid. Click play to loop the pattern.
3. Select a ball to edit its material, sound bank, pitch, volume, or pan. You can hear changes while the loop is playing.
4. Click **Save Take** to put one pass in the **Take Tray**. Use the play icon to audition it without stopping the running pattern, then drag **Drag WAV** to an audio track or clip slot.

## Step Lane

**Grid** sets the pattern length from 1 to 16 steps. **Division** offers straight, triplet (T), and dotted (D) values from whole notes (1/1) to 1/128. At 4/4, 16 steps of straight 1/16 or 12 steps of triplet 1/8 fill one bar. Step Lane, Drum Rack, and Break share this timing. **Swing** runs from 50% to 75% and delays the second step of each pair.

- Click an empty step to place a ball or click an existing ball to select it. Use the material buttons below the grid to choose a sound or recolour the selected ball. Shift-click applies the current material. Right-click clears a step. **Clear** applies to the visible grid, and steps outside a shortened grid are retained.
- **Semitones** ranges from −48 to +48. **Volume** ranges from −36 to +6 dB. Drag a ball up or down to adjust its level. Ball size reflects volume.
- **Pan** ranges from L100 to R100. Left-panned balls sit above the grid line and right-panned balls sit below it. Double-click the Pan slider to center it.
- Use the selected ball’s **Bank** menu to pick **Rack**, **Material**, **Synth**, **Texture**, or **Hybrid**. **Rack** uses the Sample Rack’s current bank and any custom sample assigned to that material. An explicit bank uses its built-in voice for that ball. Two Glass steps can therefore use different sound banks in the same loop.
- A selected ball’s **Rhythm** menu offers **Single**, **Triplet**, and **Dotted**. Triplet plays three equally spaced hits within the step. Dotted plays at the start and three quarters through the step. Both follow the swung step boundaries with the same grid length.
- Use the pattern dice to roll rhythm and material together, material alone, or rhythm alone. The lock icon and Option/Alt-click protect individual steps, including rests. **Undo Roll** restores the previous pattern.
- The left and right arrows beside **Break** rotate the Step Lane by one step. Balls, their settings, step FX, locks, and the Break move together. The drum grid plays its original steps. A Break that crosses Step 01 continues across the seam.

Use **Sync** and the BPM field in the top-right corner. With Sync on, the field shows the host tempo and is read-only. The loop starts on the next quarter-note beat if the host is playing, or immediately for audition if it is stopped. Once following the host, the loop pauses when the host stops and follows timeline jumps and loop wraps. With Sync off, click the BPM field to type a value or drag it up or down. Pattern and mix edits, manual BPM changes, and host BPM changes with Sync on update the running loop without restarting it.

### Drum Rack

Open **02 / Controls → Drums** for **Kick**, **Snare**, **Hat**, and **Perc**. The drum rows share Step Lane’s grid, tempo, and swing, and multiple rows can play on the same step. Left-click toggles a hit, left-drag writes hits across the grid, and right-drag erases them.

Use **M / S** to mute or solo the full Balls and Drums groups, each drum row, or each ball material. Multiple solos can be active, and mute takes precedence. **Save Take** captures the settings at the moment you click, even if the running loop is still updating.

### FX

Open **02 / Controls → FX**. Choose **Global** for the default effects or select a numbered step to override them. Each step can combine Stutter, Reverse, Bit Crush, and Ring Mod with its own Wet Mix and Reverse Timing. **Use Global** restores inheritance and **Dry** bypasses the step’s effects. Repeat count, division, crush depth, and ring frequency are shared.

In **Global**, **Clear** turns off the global effects and restores their default values. **Bypass** pauses the live Step Lane effects, including per-step overrides, while keeping their settings for instant recall.

The FX dice can randomize Global settings, one step, or **All occupied steps**. In the last two scopes, clicking a ball selects its step in the FX menu. Open **03 / Sample Rack** to show the rack below the controls. The FX panel scrolls in this compact layout.

### Break clips

Open the right-hand **Break** tab and choose **Random rack (audio)** or a recording from the **Take Tray**. **Start** and **Through** define an inclusive range. A clip set to Step 04 through Step 08 starts on step 4 and cuts off before step 9. It replaces the balls in that range while the drum pattern continues.

- Drag the middle of the pink range to move the whole clip. Drag either edge to resize it. The Start and Through menus update as you drag.
- Click the pink range to select the Break and open its settings in **02**. Edit its **Volume** and **Pan** below the grid in section **01**. Click a ball to switch the mixer back to that ball.
- Drag inside the **Source Slice** selection to move it along the waveform at the same length. Drag its handles or adjust **In / Out** to trim it. **Speed** ranges from 0.25× to 4× and changes pitch with playback rate. **Reverse** plays the selected slice backward.
- The Break dice randomize the source slice, speed, and direction. Click the left-hand **Break** button to open the controls and toggle the clip. While it is muted, the underlying balls play again. Enable it to restore the configured clip.
- Break is a stereo clip with its own Volume, Pan, and Mute. Material mutes change the live balls, not the clip. Soloing an individual row isolates it from Break; the Balls group M/S can control the whole clip.
- Takes are prepared in the background; the previous Break stays available until the new source is ready. Full Take audio is retained as the source; Start/Through and Source Slice change what plays, not the stored source. The range, source edits, and selected Take audio are saved with the project and user presets. **After Hours Relay** uses steps 9–12 and **Orbit Handoff** uses steps 10–13 before returning to their ball patterns.
- A random rack is generated the first time its Break needs audio. Play reuses the generated stereo source, which is embedded in the project and user presets. The circular arrow beside **Random rack** regenerates only the source audio so the range, slice, speed, and mix settings still apply.
- Use the play icon beside the Break source to audition the processed clip from its onset, including its grid duration, slice, speed, reverse, and mix. Slice, speed, reverse, volume, and pan edits take effect during audition. Click again to stop. A running Step Lane continues in the background and becomes audible again after the preview.

### Presets

The preset menu contains **54 factory presets** across Original Fills, More Fills, and Drum Grooves. The drum grooves use three kits named Velvet 808, Dust Room, and Chrome Lab. Use the paired arrows next to the menu to browse factory presets. A preset can replace a running pattern at its current beat.

Choose **Init Preset** for a blank 16-step ball and drum grid with reset effects and mix controls. It uses your current BPM, Sync setting, and imported samples. Click the save icon to the left of the preset menu to save a `.fbpreset` with the current pattern, effects, mixing, and custom audio. Choose **Open preset file** to load it again.

## Free Table

In **Gameplay → Shot**, click the table to aim, pull back for power, and release to shoot. You can also set Angle and Force on the right and press play. **Gameplay → Table** switches between **Moving Balls** and **Fixed Targets**. Click or drag a fixed target to select it and adjust **Size** in the Table controls. Each target's size and position are saved with the project. **Solid** targets bounce the cue ball and **Pass Through** targets trigger a sound on entry.

- The reset arrow in section 01 restores the factory table, shot, effects, and tempo. It keeps the Step Lane, Club Game, loaded samples, and recorded takes.
- Use **Power Break** to shoot a fresh rack. Click an object ball before shooting to choose its material sound in the Table controls. Each choice is saved with the project. Speed, elasticity, and rolling drag shape the collisions. **Effects → Impact** lets ball-to-ball hits combine materials using **Mix**, **AM**, **Ring**, or **FM**. Key Mode tunes FM carriers and resonant tails to the selected key.
- In **Moving Balls**, all six rail pockets can collect balls. **Gameplay → Pockets → Pocket Sound** adds a short drop sound and defaults to off. Call a pocket for a **Cut**, **Ring**, or **Suck** ending. The Prism Gate colors subsequent impacts, and the Capture Pocket turns an impact into a granular tail.
- **Effects → Glitch** applies Stutter, Reverse, Bit Crush, and Ring Mod per impact. **After Hit** reverses the slice after impact and **Suck-In** adds a reverse swell before impact. **Clear** restores the Glitch defaults. **Bypass** skips Glitch on new shots and retains its settings.
- **Effects → Fill** fits a selection of collisions into a pickup of half a beat, one beat, two beats, or four beats. Groove adjusts the placement of the main pickup hits. **Reroll Tone** lets you try new sound variations on the same shot path.

Each shot with audible impacts lands in the Take Tray. With Sync on, regular shots can start on the next 1/16 grid line while the host plays. Fill to Beat schedules the last main hit at a downbeat.

## Club Game

Aim by moving the mouse, pull back and release, or press **Shoot**. Pocket six balls in any order. Consecutive pots increase the score and a scratch costs 50 points. **New Rack** starts another round and keeps the session best. The game uses its own scoreboard and playback.

## Samples and WAV export

Each Sample Rack material has ten numbered sound slots. Browse with the left and right arrows. Slots 01–06 start with factory sounds, and 07–10 start empty. An empty selected slot stays silent in both preview and playback. **Auto** uses the factory variations. Play the selected sound with the triangle icon. Browsing or replacing the sound on a playing row auditions the new selection. Use the folder to load into the selected slot, or drop files onto the row to fill the available user slots. The reset arrow clears the custom sounds for that material and restores its factory slots.

The rack has Material, Synth, and Texture banks. **Hybrid** preserves the material attack and adds an electronic tail. Sample Rack and Drum Rack accept WAV, AIFF, FLAC, OGG, and MP3, including drops from DAWs that provide the underlying file. Each sample uses up to the first three seconds of mono or stereo audio. The slot contents and selection are embedded in the project and user preset.

The **Take Tray** holds session recordings as 24-bit stereo WAVs. **Keep Grid Start** preserves leading rests and pads a short Break-only print to the grid end without cutting natural tails. **Trim to First Sound** removes leading silence and does not add this end padding. Use the arrows to page through recordings, the play icon to audition them, and **Drag WAV** to move one into your session. In Ableton Live, **Collect All and Save** can keep the imported WAV with the project.

## Settings and updates

Open the gear in the header to see the build version, Blue Wings Music branding, and **Impact Visuals**. **View Release** opens the latest GitHub release even when you are already up to date. Use **Check for Updates** to check manually or enable **Check on Startup** for update notices. Download and install new versions manually.

## Build from source

Use Git, CMake 3.22 or later, and a C++17 toolchain. The default build fetches JUCE 9.0.3 and a pinned CLAP adapter. Point `RICOCHET_JUCE_PATH` and `RICOCHET_CLAP_PATH` at local checkouts if needed. Set `RICOCHET_BUILD_CLAP=OFF` when configuring with CMake to skip CLAP.

### macOS

Install the Xcode Command Line Tools and run the build script from the repository root.

```sh
bash ./build-macos.command
```

The script builds AU, VST3, CLAP, and Standalone for the local architecture. To use a local JUCE checkout or install the plug-ins for the current user, run these commands as needed.

```sh
RICOCHET_JUCE_PATH=/path/to/JUCE bash ./build-macos.command
bash ./build-macos.command --install
```

The installer checks the user and system plug-in folders for existing copies. To replace an existing local build, close the DAW and move the installed copy outside its scan paths before running the installer. Rescan plug-ins in your DAW after installation.

### Linux and Windows

CMake builds VST3, CLAP, and Standalone on both platforms. Linux builds require the ALSA, FreeType, fontconfig, X11, and libcurl development libraries.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

Add `-DRICOCHET_JUCE_PATH=/path/to/JUCE` when configuring to use a local checkout. Build products are under `RicochetFill_artefacts` in the build directory. Configure with `-DRICOCHET_INTEGRATION_TESTS=ON` and build the `ricochet_smoke` target to run the processor and editor checks in a graphical session.

See the automated checks and host verification steps. [Verification](Documentation/Verification.md)

GitHub Actions builds all three platforms after a push. A `v` tag that matches the CMake version also publishes the packages and SHA-256 checksums to GitHub Releases. The macOS package contains a universal build for macOS 12 or later. Its bundles are ad hoc signed.

Update checks use `jerryuhoo/fun-billiards` by default. To point a build at another public release repository, use `-DFUN_BILLIARDS_RELEASE_REPOSITORY=owner/repository` at CMake configure time. An empty value disables the update controls. On Linux and BSD, update checks use libcurl.
