# ESP32 Car Wash Controller Prototype

A university prototype by Levan Chagelishvili and Davit Saldadze. An ESP32 monitors a coin acceptor and sends credit and start signals to an existing self-service car wash controller. This repository includes the Arduino Wi-Fi bench firmware, the KiCad controller design, and the original bench recordings. [Project retrospective on LinkedIn](https://lnkd.in/p/dWkr-9sB)

![3D render of the ESP32 CarWash controller PCB](https://github.com/user-attachments/assets/817cb552-fe59-497a-8d57-068de88a3654)

## Demo videos

### Coin acceptor and controller bench test

The wired bench setup shows the coin acceptor, the controller display, and the browser dashboard.

https://github.com/user-attachments/assets/8d34e732-3a21-47c9-ac2d-059042f43347

### Controller display close-up

The front-panel display updates and counts down beside the browser controls.

https://github.com/user-attachments/assets/0dd81a10-d935-4229-84c6-076ed38ea09e

### Analog dashboard test

Adjusting the potentiometer changes the dashboard gauge and plot.

https://github.com/user-attachments/assets/5450e35d-2ce5-45d5-a103-6afb29fcdf7f

## Arduino Wi-Fi firmware

The firmware queues physical coin pulses on GPIO19 and forwards credit and start pulses to the existing controller. The controller owns the wash duration. A completed credit pulse arms one start request. The MQTT interface accepts a one-byte `1` to request start. The simulated credit command `2` is disabled in the example configuration. [Arduino sketch](firmware/carwash_wifi/carwash_wifi.ino)

| Signal | ESP32 pin |
| --- | --- |
| Coin pulse input | GPIO19 |
| Credit pulse output | GPIO2 |
| Start pulse output | GPIO5 |

Open `carwash_wifi.ino` in Arduino IDE with the Espressif Arduino-ESP32 board package and PubSubClient 2.8 installed. Copy `config.example.h` to `config.h` in the sketch folder, then enter your Wi-Fi settings and the IP address and credentials of an authenticated broker on an isolated bench LAN. Publish bench commands without retention. The local coin input remains available when the network is offline. [Example configuration](firmware/carwash_wifi/config.example.h)

## Hardware files

| File | Contents |
| --- | --- |
| [KiCad project](hardware/pcb_2.kicad_pro) | Project entry point |
| [Schematic](hardware/pcb_2.kicad_sch) | ESP32-WROOM-32, SIM800L, coin-selector input, and controller outputs |
| [PCB layout](hardware/pcb_2.kicad_pcb) | Editable board layout |
| [Multisim project](hardware/buck_converters.ms14) | Separate buck-converter simulation |

KiCad 9 exported the schematic, PCB, and netlist from the included design files. Some 3D views depend on external models. The archived schematic connects SIM800L VCC to the LM2596 feedback divider, so review the modem supply before fabrication.
