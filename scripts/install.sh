#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIST="${ATMOS_DIST:-$ROOT/dist-1.7.0}"
DIR="$HOME/Library/Audio/Plug-Ins/Components"
OLD="$DIR/Atmos Panner.component"
NEW="$DIR/ORBITRA.component"
if pgrep -x 'Logic Pro' >/dev/null; then
    echo 'Quit Logic Pro before installing ORBITRA.'
    exit 1
fi
mkdir -p "$DIR" "$HOME/Library/Application Support/Sawaki Studio/Backups"
STAGE=$(mktemp -d "$HOME/Library/Application Support/Sawaki Studio/Backups/ORBITRA.XXXXXXXX")
for bundle in "$OLD" "$NEW"; do
    if [[ -e "$bundle" ]]; then
        test ! -L "$bundle"
        test "$(plutil -extract CFBundleIdentifier raw "$bundle/Contents/Info.plist")" = com.wishpool.atmospanner
    fi
done
rsync -a --exclude='._*' "$DIST/ORBITRA.component/" "$STAGE/ORBITRA.component/"
codesign --verify --strict --deep "$STAGE/ORBITRA.component"
cmp "$DIST/ORBITRA.component/Contents/MacOS/ORBITRA" "$STAGE/ORBITRA.component/Contents/MacOS/ORBITRA"
mkdir "$STAGE/previous"
rollback() {
    for bundle in "$OLD" "$NEW"; do
        if [[ -d "$STAGE/previous/$(basename "$bundle")" && ! -e "$bundle" ]]; then
            mv "$STAGE/previous/$(basename "$bundle")" "$bundle"
        fi
    done
}
trap rollback ERR
for bundle in "$OLD" "$NEW"; do
    if [[ -d "$bundle" ]]; then mv "$bundle" "$STAGE/previous/"; fi
done
mv "$STAGE/ORBITRA.component" "$NEW"
trap - ERR
echo "Previous AU backup: $STAGE/previous"
if [[ "${ATMOS_INSTALL_APP:-0}" == 1 ]]; then
    mkdir -p "$HOME/Applications"
    rsync -a --exclude='._*' "$DIST/ORBITRA.app/" "$STAGE/ORBITRA.app/"
    codesign --verify --strict --deep "$STAGE/ORBITRA.app"
    if [[ -e "$HOME/Applications/ORBITRA.app" ]]; then mv "$HOME/Applications/ORBITRA.app" "$STAGE/previous/"; fi
    mv "$STAGE/ORBITRA.app" "$HOME/Applications/"
fi
killall -u "$USER" -TERM AudioComponentRegistrar 2>/dev/null || true
echo "Audio FX → Audio Units → Sawaki Studio → ORBITRA"
