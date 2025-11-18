# heating-controller-esp32-mqtt

This is a fairly advanced heating controller using MQTT over WiFi. Designed for ESP32, with relays for all the heating valves.

Zones are triggered via MQTT or thermostats. Zone names are currently hard-coded.

Right now, it is configured for three heating zones, with a fourth zone for domestic hot water.

Open sourcing this to see if there's any interest from others in taking it further. Let me know if you find it useful, fork it, raise issues, do what you will!

I have designed some custom hardware to go with this:

https://github.com/aberridg/heating-controller-esp32-hardware

## Finite State Machine Architecture

This controller uses a proper Finite State Machine (FSM) implementation for managing zone and valve states. The FSM provides:

- **Clear state transitions** - All valid state changes are explicitly defined
- **Automatic validation** - Invalid transitions are prevented automatically
- **Comprehensive logging** - All state changes are logged for debugging
- **Type safety** - Compile-time checking prevents state-related bugs

For detailed documentation on the FSM architecture, see [FSM_DOCUMENTATION.md](FSM_DOCUMENTATION.md).

### Key Components

- `FSM.h` - Generic, reusable FSM template class
- `HeatingZone` - Uses FSM to manage zone states (off, on, requested, cooldown, etc.)
- `Valve` - Uses FSM to manage valve positions (closed, opening, open, closing, failed states)

Notes for me:

Flashing the board over USB doesn't work without using a hub, and a USB-C to USB-C cable.

My main laptop doesn't allow esptool to upload OTA.

Solution is to copy the generated binary to a Linux machine, run: 

wget https://raw.githubusercontent.com/espressif/arduino-esp32/master/tools/espota.py

(to get the ESP OTA tool)

And then:

python3 ~andrew/espota.py -d -i 192.168.whatever -f /mnt/wherever/heating_control.ino.bin





