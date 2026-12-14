# heating-controller-esp32-mqtt

This is a fairly advanced heating controller using MQTT over WiFi. Designed for ESP32, with relays for all the heating valves.

Zones are triggered via MQTT or thermostats. Zone names are currently hard-coded.

Right now, it is configured for three heating zones, with a fourth zone for domestic hot water.

Open sourcing this to see if there's any interest from others in taking it further. Let me know if you find it useful, fork it, raise issues, do what you will!

I have designed some custom hardware to go with this:

https://github.com/aberridg/heating-controller-esp32-hardware

## Building, testing and updating

    tools/setup.sh    # once: installs everything into .tools/
    tests/run.sh      # unit tests, on this computer, no board needed
    tools/build.sh    # tests, then builds the firmware
    tools/upload.sh   # sends it to the board over Wi-Fi

Two private files are needed in `heating_control/` (git ignores both):

- `WifiPassword.h`: `const char* password = "...";`
- `MqttLogin.h`: copy `MqttLogin.example.h` and fill it in.

New firmware is on trial. Unless it is reachable over Wi-Fi for two minutes without a break, the
board goes back to the previous firmware after ten minutes, or if it keeps restarting. This can't
help if the firmware crashes before `setup()` begins.

## How a zone works

`heating_control/ZoneStates.h` holds the whole state machine as one table. Pump and boiler have no
states: they follow from the valves every second. The pump runs while a valve lets water through, the
boiler while a zone is heating, 10 seconds after the pump.

When the last room goes off, the boiler stops and its heat is pumped into the hot water for
15 minutes (`LEFTOVER_TIME` in `Devices.h`), also while hot water is inhibited. The boiler stays off.

| Topic | Meaning |
|---|---|
| `heating/Mill` | command: `on`, `off`, `inhibit`, `uninhibit` (same for `EngR`, `Gran`, `DHW`) |
| `heating/Mill_pub` | repeats the last command |
| `heating/Mill_state` | what the zone is really doing, or `valve stuck closed` / `valve stuck open` |
| `heating/DHW_thermostat_pub`, `heating/pump_pub`, `heating/boiler_pub` | `on` or `off` |

Repeat `on` regularly: it is forgotten after 3 h 20 min. Hot water follows its thermostat, not `on` and `off`.

Notes for me:

Flashing the board over USB doesn't work without using a hub, and a USB-C to USB-C cable.

My main laptop doesn't allow esptool to upload OTA.

Solution is to copy the generated binary to a Linux machine, run: 

wget https://raw.githubusercontent.com/espressif/arduino-esp32/master/tools/espota.py

(to get the ESP OTA tool)

And then:

python3 ~andrew/espota.py -d -i 192.168.whatever -f /mnt/wherever/heating_control.ino.bin





