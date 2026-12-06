#!/bin/sh
# Configure Meson with -Dlocaledir=/absolute/path/to/local/locale and pass
# the same directory here. Keep the distribution's Nemo catalog intact.
set -eu
out=${1:?Pass the test build locale directory}/de/LC_MESSAGES
base=/usr/share/locale/de/LC_MESSAGES/nemo.mo
mkdir -p "$out"
if [ "$out/nemo.mo" -ef "$base" ]; then
    echo "Choose a separate locale directory for the test build." >&2
    exit 1
fi
tmp=$(mktemp -d)
trap 'rm -f "$tmp/base.po" "$tmp/merged.po"; rmdir "$tmp"' EXIT
msgunfmt "$base" -o "$tmp/base.po"
msgcat --use-first "$(dirname "$0")/de.po" "$tmp/base.po" -o "$tmp/merged.po"
msgfmt --check "$tmp/merged.po" -o "$out/nemo.mo"
