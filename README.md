# JC-1 Mini CRT

A tiny 3D-printed CRT monitor that runs the 1992 screensaver **Johnny
Castaway** on an ESP32-S3 touch display, plus ten original screensavers.
It keeps time over Wi-Fi, follows day and night like the original, plays
the sounds through a small speaker and can be controlled from a web page.

<p>
<img src="docs/images/finished-johnny.jpg" alt="JC-1 Mini CRT with Johnny on his island" width="360">
<img src="docs/images/demo.gif" alt="Johnny Castaway running on the JC-1" width="480">
</p>

[Short video (MP4)](docs/images/demo.mp4) · [Build guide (PDF)](docs/build-guide.pdf)

> **No game data included.** Johnny Castaway is © Sierra/Dynamix. You need
> the two data files from your own copy of the original screensaver
> (see [Game data](#game-data)).

## Features

- Johnny Castaway, pixel-identical to the reference engine
  [jc_reborn](https://github.com/jno6809/jc_reborn), on a 640x480 image
- Ten original screensavers: Aquarium, Fireplace, Lava Lamp, Rain,
  Pipes, Starfield, Game of Life, Plasma, Tunnel, Nixie Clock
- "Rotate" program: Johnny and a random screensaver take turns every 30 minutes
- Optional CRT look: darker edges and rounded corners matching the case window
- Clock over Wi-Fi (NTP), time zone selectable, day and night either as in
  the original or following the real sun
- Sound through a MAX98357A amplifier and a small speaker
- Settings on the display (long press) and on a web page in your home network
- Case designed in Autodesk Fusion, fully parametric, prints without supports

<p>
<img src="docs/images/saver-rain.jpg" alt="Rain" width="200">
<img src="docs/images/saver-plasma.jpg" alt="Plasma" width="200">
<img src="docs/images/saver-stars.jpg" alt="Starfield" width="200">
<img src="docs/images/saver-tunnel.jpg" alt="Tunnel" width="200">
</p>

## What you need

| Part | Notes |
|---|---|
| Waveshare **ESP32-S3-Touch-LCD-2.8B** | 2.8" 480x640 IPS, touch, RTC, microSD slot |
| MAX98357A I2S amplifier breakout | often sold as "HW-792" |
| Speaker 8 Ω, about 27 x 30 x 15 mm | mounting tabs 44 mm apart |
| USB-C extension, 15 cm ribbon cable, right-angle plug | USB 2.0 is enough |
| microSD card | any size, FAT32 |
| 5 Dupont jumper wires (female to female) | amplifier to the board |
| 14x M3 heat-set inserts | for 4.0 mm holes, 8 mm deep |
| 14x M3 x 10 socket head screws | one length for everything |
| 5 mm LED (optional) | decoration |
| PLA in two colours | case and logo |

Full bill of materials with example links, print settings and step-by-step
assembly: **[Build guide (PDF)](docs/build-guide.pdf)**.

## Quick start

1. **Print the case** (see [case/](case/README.md)).
2. **Wire the amplifier** to the pin header of the board:

   ![Wiring](docs/wiring.png)

   | MAX98357A | Board |
   |---|---|
   | Vin | 5V |
   | GND | G |
   | BCLK | GPIO16 |
   | LRC | TXD (GPIO43) |
   | DIN | RXD (GPIO44) |

   GAIN and SD stay unconnected (amplifier on, mono, 9 dB).
3. **Flash the firmware** from the browser: open the
   [web flasher](https://skillos.github.io/jc1-mini-crt/) in Chrome or Edge,
   connect the board with USB and click *Install*. Alternatively flash
   `firmware/bin/jc1-mini-crt.bin` at address `0x0` with
   [esptool-js](https://espressif.github.io/esptool-js/) or `esptool.py`.
4. **Prepare the microSD card** (FAT32) with the game data in the root folder.
5. Insert the card, power the board. After a short test image Johnny starts.
6. **Long press** the screen for 1.5 seconds to open the settings: connect
   to Wi-Fi, pick your time zone, choose a program.

## Game data

Copy these files from your copy of Johnny Castaway to the root of the SD card:

| File | Size (bytes) |
|---|---|
| `RESOURCE.MAP` | 1461 |
| `RESOURCE.001` | 1175645 |
| `sound0.wav` ... `sound24.wav` (optional) | see [reference/README.md](reference/README.md) |

Without sound files Johnny runs silently. The screensavers do not need any
data.

## Using it

**On the display** (long press anywhere for 1.5 s):

- *Program*: Johnny, Rotate or one of the screensavers
- *Brightness* and *CRT* (CRT look on/off)
- *Volume* and *Test* (short test tone)
- *Day/Night*: *Original* (as in 1992: night when the hour modulo 8 is 0 or 7)
  or *Real time* (sunrise and sunset in your time zone)
- *Clock*: *Set* (date, time and time zone) or *Wi-Fi* (choose network,
  type password)
- *Story day* (top right): Johnny's story runs over 11 days, one step for
  every new calendar day the monitor runs. After day 11 it starts again by
  itself. *Restart* (tap twice) begins again at day 1. The monitor
  restarts briefly, so the island and the raft match day 1.

**Web page:** once connected to Wi-Fi, the address is shown on the Wi-Fi
page (for example `http://192.168.1.50`). The page has the same settings
plus "Use time from this device". There is no password, so only use it in
your home network. The Wi-Fi password is never shown. Tip: give the monitor a
fixed IP address in your router.

<p>
<img src="docs/images/settings-page.jpg" alt="Settings on the display" width="300">
<img src="docs/images/web-page.jpg" alt="Web page on a phone" width="220">
</p>

**Without Wi-Fi:** set the clock on the display, or put a file `time.txt`
with `YYYY-MM-DD HH:MM` (local time) on the SD card. It is read at startup
and renamed to `time_ok.txt`. The board has no clock battery, so without
Wi-Fi the time is lost when it is unplugged.

**Settings file:** everything is stored in `johnny.cfg` on the SD card
(plain text, including the Wi-Fi password).

**Startup colours:** red = SD card not readable, orange = game data missing,
blinking backlight = display error.

## Building from source

Firmware (ESP-IDF v5.3.2):

```bash
cd firmware
idf.py set-target esp32s3
idf.py build
idf.py -p /dev/ttyACM0 flash monitor
```

PC version for testing (Linux, SDL2), run it in the folder with the game data:

```bash
sudo apt install build-essential libsdl2-dev
cd pc && make
cd /path/to/game/data && /path/to/jc1-mini-crt/pc/jc1-mini-crt window
```

A long click opens the settings page. `JC_PANEL=1` shows the image rotated
like on the board, `JC_SCALE=2` enlarges the window. A Windows build is
possible with MinGW (`make windows`, see `pc/Makefile`).

`tests/compare.sh` checks the engine frame by frame against the unmodified
jc_reborn in `reference/`.

## Project layout

| Folder | Contents |
|---|---|
| `engine/` | Johnny Castaway engine (from jc_reborn, plain C, 8-bit graphics) |
| `platform/` | Hardware interface: `esp32/` (display, SD, RTC, audio, touch, Wi-Fi, web), `sdl/` (PC) |
| `ui/` | Settings pages, screensavers, CRT effect, time zones (platform independent) |
| `firmware/` | ESP-IDF project and the ready-to-flash binary |
| `pc/` | Makefile for the PC version |
| `case/` | STL files, Fusion script and assembly notes |
| `docs/` | Build guide and wiring diagram |
| `reference/` | Unmodified jc_reborn, used by the tests |
| `tests/` | Pixel comparison and preview tools |

## Credits and licence

- Engine based on [jc_reborn](https://github.com/jno6809/jc_reborn) by
  Jérémie Guillaume (GPLv3), which builds on the work of Hans Milling
  ([JCOS](https://github.com/nivs1978/Johnny-Castaway-Open-Source)).
- Font: font8x8 by Daniel Hepper (public domain).
- Johnny Castaway is © 1992 Sierra On-Line / Dynamix. This project is not
  affiliated with them and contains none of the original data.

Firmware and software: **GNU GPL v3** (see `LICENSE`).
Case (STL files and Fusion script): **CC BY-NC-SA 4.0** (see `case/LICENSE`).
