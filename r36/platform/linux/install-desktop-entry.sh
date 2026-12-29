#!/bin/sh
# Adds seq4all to your applications menu (for this user only).
# Run it again after moving this folder; delete the .desktop file to remove it.
here="$(cd "$(dirname "$0")" && pwd)"
apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
mkdir -p "$apps"
cat > "$apps/seq4all.desktop" <<EOD
[Desktop Entry]
Type=Application
Name=seq4all
Comment=MIDI sequencer
Exec="$here/seq4all.sh"
Icon=$here/seq4all.png
Terminal=false
Categories=AudioVideo;Audio;Music;
EOD
chmod 644 "$apps/seq4all.desktop"
echo "Added: $apps/seq4all.desktop"
