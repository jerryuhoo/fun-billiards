# Fun Billiards 0.1 verification

## Automated checks

Run the CTest suite from a configured build directory.

```sh
ctest --test-dir build -C Release --output-on-failure
```

- `engine` covers fixed and moving collisions, tempo and swing, sound banks, per-step FX, and the audio of bounded and wrapped Break clips.
- `selective_dice` covers locks, dice scopes, per-ball settings, and Step Lane rotation with independent drum rows.
- `capture_start` covers 24-bit export trimming and reverse pre-roll.
- `club_game` covers collision outcomes, pocket scoring, scratches, and game feedback.
- `drum_bank` covers the original drum voices, step timing, and stereo mixing.

For processor and editor tests, configure with `-DRICOCHET_INTEGRATION_TESTS=ON`. Build and run `ricochet_smoke` in a graphical session and pass a temporary output directory. It exercises host timing with a mocked playhead, real audio blocks, WAV export and preview, editor interactions, live Break audition edits, and exact recall of embedded samples and random Break audio. The workflow regressions cover live host tempo changes without restarting, immediate Take export after edits, full-length Break Takes with preset/project round-trips, mixer isolation for printed Break clips, and silent Sample Rack slots. Additional regression cases cover DAW seeks, loops and stop/resume, Take audition without interrupting the pattern, audio-device reset while rendering, and grid-length export of short Breaks without clipping longer tails, and background Break loading with cancellation and recovery. Engine tests also verify pitched sample playback rejects aliases while preserving base pitches.

## macOS build checks

Use the macOS build script to generate AU, VST3, and Standalone. Confirm that all three report version 0.1 and that the editor displays v0.1. The Audio Unit version is represented by a three-part number in macOS validation.

```sh
auval -v aumu RcFl RcLb
```

The installed AU should report **Blue Wings Music** as its manufacturer. In Ableton Live, check **Plug-Ins → Blue Wings Music** to verify the installed device's placement. Host-dependent steps such as dropping a WAV into a Live Set can be checked directly in the host.
