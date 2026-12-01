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
- `processor_editor` exercises the processor, GUI, state recall, and stereo output together. Configure with `-DRICOCHET_INTEGRATION_TESTS=ON` to include it. CI runs this suite on macOS, Windows, and Linux, using a virtual display on Linux.
- The format tests load the built VST3 and CLAP from disk and check identity, parameter/state round-trips, and stereo processing. macOS also registers the built AU factory inside its test process and renders through Audio Unit APIs.

Linux CI enables AddressSanitizer and UndefinedBehaviorSanitizer on the five core test executables. To run the same checks locally with GCC or Clang, configure with `-DRICOCHET_SANITIZE_CORE_TESTS=ON`.

Run `ricochet_smoke` directly in a graphical session with an output directory to keep its WAVs and screenshots. CTest uses a fresh temporary directory for each run and keeps the output on failure. The suite uses a simulated host playhead and real audio blocks to check transport, export, preview, live edits, and exact recall of embedded samples and random Break audio.

## macOS build checks

Use the macOS build script to generate AU, VST3, CLAP, and Standalone. Confirm that each reports version 0.1 and that the editor displays v0.1. The Audio Unit version is represented by a three-part number in macOS validation.

```sh
auval -v aumu RcFl RcLb
```

The installed AU should report **Blue Wings Music** as its manufacturer. In Ableton Live, check **Plug-Ins → Blue Wings Music** to verify the installed device's placement. Host-dependent steps such as dropping a WAV into a Live Set can be checked directly in the host.
