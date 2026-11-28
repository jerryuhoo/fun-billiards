#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ "$(uname -s)" != Darwin ]]; then echo "This script is for macOS. Use CMake directly on Linux or Windows."; exit 1; fi
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
command -v cmake >/dev/null || { echo "Install CMake 3.22+ and re-run. With Homebrew: brew install cmake"; exit 1; }
xcode-select -p >/dev/null 2>&1 || { echo "Install the Xcode Command Line Tools: xcode-select --install"; exit 1; }
product="Fun Billiards"
base="$HOME/Library/Audio/Plug-Ins"
vst="$base/VST3/$product.vst3"
au="$base/Components/$product.component"
clap="$base/CLAP/$product.clap"
if [[ "${1:-}" == "--install" ]]; then
  for root in "$base" "/Library/Audio/Plug-Ins"; do
    copies=(
      "$root/VST3/Ricochet Fill.vst3" "$root/Components/Ricochet Fill.component"
      "$root/VST3/$product.vst3" "$root/Components/$product.component" "$root/CLAP/$product.clap"
    )
    for existing in "${copies[@]}"; do
      if [[ -e "$existing" || -L "$existing" ]]; then
        printf 'A copy already exists at:\n%s\nClose your DAW and move it to a folder outside the plug-in scan paths, then retry. No files were changed.\n' "$existing"
        exit 1
      fi
    done
  done
fi
build="build-macos-$(uname -m)"
args=()
if [[ -n "${RICOCHET_JUCE_PATH:-}" ]]; then args+=("-DRICOCHET_JUCE_PATH=$RICOCHET_JUCE_PATH"); fi
if [[ -n "${RICOCHET_CLAP_PATH:-}" ]]; then args+=("-DRICOCHET_CLAP_PATH=$RICOCHET_CLAP_PATH"); fi
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release "${args[@]}"
cmake --build "$build" --config Release --target RicochetFill_VST3 RicochetFill_AU RicochetFill_CLAP RicochetFill_Standalone --parallel 4
result="$PWD/$build/RicochetFill_artefacts/Release"
printf '\nStandalone: %s\nVST3: %s\nAudio Unit: %s\nCLAP: %s\n' "$result/Standalone" "$result/VST3" "$result/AU" "$result/CLAP"
if [[ "${1:-}" == "--install" ]]; then
  mkdir -p "$base/VST3" "$base/Components" "$base/CLAP"
  ditto "$result/VST3/$product.vst3" "$vst"
  ditto "$result/AU/$product.component" "$au"
  ditto "$result/CLAP/$product.clap" "$clap"
  printf '\nInstalled for the current macOS account. Rescan plug-ins in your DAW.\n'
fi
