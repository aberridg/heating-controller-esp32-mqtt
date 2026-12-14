#!/bin/sh
# Installs the compiler, ESP32 tools and libraries into .tools/ (not system-wide). Linux x86-64; needs python3-venv and git.
# Versions are pinned so that the firmware builds the same way every time.
set -e
cd "$(dirname "$0")/.."; mkdir -p .tools; cd .tools
[ -x venv/bin/python ] || python3 -m venv venv
venv/bin/pip -q install ziglang==0.17.1
if [ ! -x arduino-cli ]; then
  f=arduino-cli_1.6.0_Linux_64bit.tar.gz
  u=https://github.com/arduino/arduino-cli/releases/download/v1.6.0
  python3 - "$u" "$f" <<'P'
import hashlib, sys, urllib.request
u, f = sys.argv[1:]
d = urllib.request.urlopen(f"{u}/{f}").read()
sums = urllib.request.urlopen(f"{u}/1.6.0-checksums.txt").read().decode()
assert hashlib.sha256(d).hexdigest() in sums, "arduino-cli checksum does not match"
open(f, "wb").write(d)
P
  tar xzf "$f" arduino-cli; rm "$f"
fi
cat > arduino-cli.yaml <<C
board_manager:
  additional_urls: [https://espressif.github.io/arduino-esp32/package_esp32_index.json]
directories: {data: $PWD/data, downloads: $PWD/downloads, user: $PWD/user}
C
a="./arduino-cli --config-file arduino-cli.yaml"
$a core update-index; $a lib update-index
$a core install esp32:esp32@2.0.17
$a lib install PubSubClient@2.8 elapsedMillis@1.0.6 LinkedList@1.3.3 NTPClient@3.2.1 "ESP8266 and ESP32 OLED driver for SSD1306 displays@4.6.2"
echo "Ready. Next: tools/build.sh"
