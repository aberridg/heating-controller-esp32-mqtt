#!/bin/sh
# Runs the tests, then builds build/firmware/heating_control.ino.bin.
set -e
cd "$(dirname "$0")/.."
for f in WifiPassword.h MqttLogin.h; do
  [ -f "heating_control/$f" ] || { echo "Missing heating_control/$f - see README.md"; exit 1; }
done
rm -rf build/firmware
tests/run.sh
.tools/arduino-cli --config-file .tools/arduino-cli.yaml compile -b esp32:esp32:esp32 --output-dir build/firmware heating_control
ls -l build/firmware/heating_control.ino.bin
