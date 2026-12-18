# Ready-to-flash firmware

`jc1-mini-crt.bin` is the complete firmware in one file (bootloader,
partition table, application) for the Waveshare ESP32-S3-Touch-LCD-2.8B.
It contains no game data.

**Easiest:** the [web flasher](https://skillos.github.io/jc1-mini-crt/)
(Chrome or Edge on a PC).

**Manually in the browser:** open https://espressif.github.io/esptool-js/,
*Connect*, flash address **0x0**, choose the file, *Program*. Then unplug
the board and plug it in again.

**With esptool.py:**

```bash
esptool.py --chip esp32s3 write_flash 0x0 jc1-mini-crt.bin
```

If the board is not detected: hold BOOT, press and release RESET, release
BOOT, then try again.

## Reading the log

On the esptool-js page after flashing: *Disconnect*, then *Connect* in the
*Console* section, choose the port and press *Reset*. The firmware waits two
seconds after startup so the beginning of the log is not lost.

What the display shows:

- dark: firmware not running (check the log)
- blinking backlight: display could not be initialised
- red: SD card not readable
- orange: RESOURCE.MAP or RESOURCE.001 missing
