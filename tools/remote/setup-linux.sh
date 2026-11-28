#!/bin/sh
# Sets up the test server on a Linux computer once (the remote test plan, part 5: the Fedora VM).
# Run in its desktop session, from the folder holding ww, server.ww and remote.ww (on the VM,
# the shared folder: sh /mk/ww-remote/setup-linux.sh). It puts the three in the server's own
# folder, where its updates go from then on, makes it start at sign-in, minimized, and starts it
# now: its window shows the pairing code to give the runner on the other computer.
set -e
from=$(cd "$(dirname "$0")" && pwd)
prog="${XDG_DATA_HOME:-$HOME/.local/share}/WinterWolf/remote-server/program"
for f in ww server.ww remote.ww; do
  [ -f "$from/$f" ] || { echo "no $f in $from"; exit 1; }
done
mkdir -p "$prog"
cp "$from/ww" "$from/server.ww" "$from/remote.ww" "$prog/"
chmod 755 "$prog/ww"
echo "the server's folder: $prog"
"$prog/ww" --version | head -1 || { echo "this ww does not start here (its glibc: ldd --version)"; exit 1; }

# Started at sign-in from now on (an entry in ~/.config/autostart), as it is started below.
"$prog/ww" "$prog/server.ww" --install

# The firewall: the VM's network forwards this computer's 47540 (runs) and 47541 (pairing).
if command -v firewall-cmd >/dev/null 2>&1 && firewall-cmd --state >/dev/null 2>&1; then
  zone=$(firewall-cmd --get-default-zone 2>/dev/null)
  ports=$(firewall-cmd --zone="$zone" --list-ports 2>/dev/null)
  case "$zone $ports" in
    *FedoraWorkstation*|*1025-65535/tcp*|*47540-47541/tcp*) echo "the firewall ($zone) lets 47540 and 47541 in" ;;
    *) echo "the firewall ($zone) may keep 47540 and 47541 out; to let them in, run:"
       echo "  sudo firewall-cmd --permanent --zone=$zone --add-port=47540-47541/tcp && sudo firewall-cmd --reload" ;;
  esac
fi

# Started now, in this session, its window showing; this script ends. What it says on starting
# kept in start.log beside its folder, and shown where it does not stay up.
log="$prog/../start.log"
nohup "$prog/ww" "$prog/server.ww" >"$log" 2>&1 &
pid=$!
sleep 5
if kill -0 "$pid" 2>/dev/null; then
  echo "the server started: its window shows the pairing code"
else
  echo "the server did not stay up; what it said ($log):"
  cat "$log"
  exit 1
fi
