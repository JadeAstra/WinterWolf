#!/bin/sh
# Puts Pebble, Let's Encrypt's test ACME server, in ~/pebble for tests/web_acme.ww (Linux, x86-64):
# its v2.10.3 release, checked against the SHA-256 GitHub gives for it, then unpacked. Pebble is
# Mozilla Public License 2.0, kept apart in its own folder and only run by the test, never built in.
#   sh tools/acme/pebble-setup.sh
set -e
VERSION=v2.10.3
SHA256=7e33cf3e426b67e9e647c44e8cc91683caa8ab331f7a99e5e27fcee291c4c7e2
DIR="$HOME/pebble"
mkdir -p "$DIR/dl"
cd "$DIR/dl"
if [ ! -f pebble-linux-amd64.tar.gz ]; then
  FROM="https://github.com/letsencrypt/pebble/releases/download/$VERSION/pebble-linux-amd64.tar.gz"
  # (A new Ubuntu has wget and no curl.)
  if command -v curl >/dev/null; then curl -sSfL -o pebble-linux-amd64.tar.gz "$FROM"
  else wget -q -O pebble-linux-amd64.tar.gz "$FROM" || { echo "could not download $FROM"; rm -f pebble-linux-amd64.tar.gz; exit 1; }; fi
fi
echo "$SHA256  pebble-linux-amd64.tar.gz" | sha256sum -c - >/dev/null || { echo "the archive's SHA-256 is not $VERSION's: removed"; rm -f pebble-linux-amd64.tar.gz; exit 1; }
tar -xzf pebble-linux-amd64.tar.gz -C "$DIR"
PEBBLE=$(find "$DIR" -type f -name pebble -not -path "$DIR/dl/*" | head -1)
chmod +x "$PEBBLE"
echo "$PEBBLE"
