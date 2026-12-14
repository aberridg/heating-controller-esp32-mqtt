#!/bin/sh
# Sends build/firmware to the board over Wi-Fi. Usage: tools/upload.sh [address] [file.bin]
set -e
cd "$(dirname "$0")/.."
ip=${1:-192.168.0.6}; bin=${2:-build/firmware/heating_control.ino.bin}
[ -f "$bin" ] || { echo "No firmware at $bin - run tools/build.sh first"; exit 1; }
if [ -z "$2" ] && [ -n "$(find heating_control -newer "$bin" -type f)" ]; then echo "The code has changed since the last build - run tools/build.sh"; exit 1; fi
if strings "$bin" 2>/dev/null | grep -qx placeholder; then echo "This build has a placeholder password. Not sending it."; exit 1; fi
ping -c 3 -W 2 "$ip" >/dev/null || { echo "$ip does not answer"; exit 1; }
echo "About to update the heating controller at $ip with $bin."
echo "The board restarts afterwards with all zones off. Best done with the boiler off and cooled down."
printf "Type yes to send it: "; read -r a; [ "$a" = yes ] || { echo "Nothing sent."; exit 1; }
espota=$(find .tools/data -name espota.py | head -1)
python3 "$espota" -d -r -i "$ip" -p 3232 -P 3233 -f "$bin"
echo "Sent. Waiting for it to come back..."; sleep 15
for i in 1 2 3 4 5 6 7 8; do ping -c 1 -W 2 "$ip" >/dev/null && { echo "It is back on the network. Leave it powered for at least 12 minutes: it is on trial."; exit 0; }; sleep 5; done
echo "Not back yet. Leave it powered: if it can't get online, it returns to the previous firmware after about 10 minutes."; exit 1
