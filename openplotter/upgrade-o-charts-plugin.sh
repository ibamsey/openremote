#!/usr/bin/env bash
# Upgrade OpenCPN o-charts plugin on OpenPlotter (Debian 12 arm64).
# Fixes shop API error code 5 ("plugin version is obsolete").
set -euo pipefail

VERSION="${1:-v2.2.1}"
TARGET="debian-arm64-A64-12"
METADATA="o-charts-${VERSION}-${TARGET}.xml"
URL="https://raw.githubusercontent.com/OpenCPN/plugins/master/metadata/${METADATA}"
TARBALL_URL=$(curl -sL "$URL" | sed -n 's:.*<tarball-url>\(.*\)</tarball-url>.*:\1:p' | tr -d ' ')
CHECKSUM=$(curl -sL "$URL" | sed -n 's:.*<tarball-checksum>\(.*\)</tarball-checksum>.*:\1:p' | tr -d ' ')

if [[ -z "$TARBALL_URL" ]]; then
  echo "Failed to resolve tarball URL from $URL" >&2
  exit 1
fi

echo "Installing o-charts $VERSION from:"
echo "  $TARBALL_URL"

pkill -x opencpn 2>/dev/null || true
sleep 2

WORKDIR=$(mktemp -d)
trap 'rm -rf "$WORKDIR"' EXIT
curl -sL -o "$WORKDIR/plugin.tar.gz" "$TARBALL_URL"
echo "$CHECKSUM  $WORKDIR/plugin.tar.gz" | sha256sum -c -

BACKUP_DIR="$HOME/opencpn-backups/plugin-$(date +%Y%m%d-%H%M%S)"
mkdir -p "$BACKUP_DIR"
cp -a "$HOME/.local/lib/opencpn/libo-charts_pi.so" "$HOME/.local/bin/oexserverd" "$BACKUP_DIR/" 2>/dev/null || true

tar -xzf "$WORKDIR/plugin.tar.gz" -C "$WORKDIR"
ROOT=$(find "$WORKDIR" -maxdepth 1 -type d -name 'o-charts-*' | head -1)
mkdir -p "$HOME/.local/lib/opencpn" "$HOME/.local/bin" "$HOME/.local/share/opencpn/plugins"
cp -a "$ROOT/lib/opencpn/libo-charts_pi.so" "$HOME/.local/lib/opencpn/"
cp -a "$ROOT/bin/oexserverd" "$HOME/.local/bin/"
cp -a "$ROOT/share/opencpn/plugins/o-charts_pi" "$HOME/.local/share/opencpn/plugins/"

echo "Installed. Backup at $BACKUP_DIR"
echo "Restart OpenCPN, then Options -> Charts -> o-charts -> Validate Installed Chart Set"
