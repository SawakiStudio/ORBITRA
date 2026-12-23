#!/usr/bin/env bash
set -euo pipefail

# Removes only the clearly named ORBITRA artifacts installed by this
# project. Your Logic projects and saved .atmos-panner files are not touched.

COMPONENTS="$HOME/Library/Audio/Plug-Ins/Components"
AU="$COMPONENTS/ORBITRA.component"
APP="$HOME/Applications/ORBITRA.app"
VST="$HOME/Library/Audio/Plug-Ins/VST3/ORBITRA.vst3"

for target in "$AU" "$APP" "$VST"; do
    case "$target" in
        "$HOME/Library/Audio/Plug-Ins/Components/ORBITRA.component"|\
        "$HOME/Applications/ORBITRA.app"|\
        "$HOME/Library/Audio/Plug-Ins/VST3/ORBITRA.vst3") ;;
        *) echo "Refusing unexpected target: $target" >&2; exit 1 ;;
    esac
    if [ -e "$target" ]; then
        echo "Removing $target"
        rm -rf "$target"
    fi
done

killall -9 AudioComponentRegistrar 2>/dev/null || true
echo "ORBITRA plug-ins removed. Quit and reopen Logic Pro."

