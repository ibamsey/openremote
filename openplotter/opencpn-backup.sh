#!/bin/bash
# Backup OpenCPN config on the Pi before changes or voyages.
set -euo pipefail

ts=$(date +%Y%m%d-%H%M%S)
dest="$HOME/opencpn-backups/$ts"
mkdir -p "$dest"

cp -a "$HOME/.opencpn/opencpn.conf" "$dest/"
if [[ -f "$HOME/.opencpn/chartlist.dat" ]]; then
  cp -a "$HOME/.opencpn/chartlist.dat" "$dest/"
fi
if [[ -f "$HOME/.opencpn/navobj.xml" ]]; then
  cp -a "$HOME/.opencpn/navobj.xml" "$dest/"
fi

echo "OpenCPN backup saved to $dest"
