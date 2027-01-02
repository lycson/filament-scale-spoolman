# Filament scale for Spoolman

**English** · [Deutsch](README.de.md)

Place a spool, wait a moment, done: the scale recognizes the spool by its NFC tag, weighs it and saves the remaining filament in [Spoolman](https://github.com/Donkie/Spoolman).

![Finished filament scale with the platform on the left and the display on the right](docs/bilder/waage.jpg)

![Three screens of the scale: calibrate first, assign an unknown tag, spool weighed](docs/bilder/anzeige-en.png)

- **Weigh without tapping:** the weight is saved by itself once the spool lies still.
- **Add new spools at the scale:** place an unknown tag and assign it.
- **No weighing gets lost:** if Spoolman is not reachable, the scale keeps the value and sends it later.
- **Updates without a cable:** with one button in the web interface.
- **English and German:** you can switch at any time.

The firmware is based on the [Filament-Waage by e2mars82](https://github.com/e2mars82/Filament-Waage). There, the scale is used with a server called Spulenwerk. This still works here, but that part is only available in German, see [Spulenwerk](docs/spulenwerk.md).

## What you need

| Part | Note |
| --- | --- |
| ESP32 display E32R35T, 3.5 inch | with touch, labeled "ESP32-32E 320x480" |
| Load cell up to 5 kg and HX711 | the HX711 is the small board for the load cell |
| PN532 NFC reader | the version with the two small switches |
| NFC tags | one per spool, for example NTAG213 or NTAG215 |
| Spoolman in your home network | tested with version 0.27.1, address starting with `http://` |
| 3D-printed case | [Model by e2mars on MakerWorld](https://makerworld.com/en/models/3300977-filament-scale-and-filament-manager#profileId-3746361), print profile for 3.5 inch |
| USB data cable | a charge-only cable does not work |
| Battery and switch (optional) | 3.7 V LiPo, for example 3000 mAh, and a small slide switch |
| Weight for calibration | exactly known, ideally 500 g to 1 kg |

You do not need an SD card with Spoolman. The scale also works without an NFC reader; you then choose the spool on the display.

## 1. Wiring

**Unplug USB first.** If a battery is connected, turn off its switch as well. Otherwise the display still has power.

![Wiring of display, HX711, load cell, PN532 and battery with switch](docs/bilder/verdrahtung-en.svg)

| From | Pin | To the display |
| --- | --- | --- |
| PN532 | VCC | 3.3 V |
| PN532 | GND | GND |
| PN532 | SDA | IO32 |
| PN532 | SCL | IO25 |
| HX711 | VCC | 3.3 V |
| HX711 | GND | GND |
| HX711 | SCK (or CLK) | IO21 |
| HX711 | DT (or DOUT) | IO39 |

The pins on your boards may be in a different order. Go by the labels.

The load cell connects to the HX711: red to E+, black to E−, white to A−, green to A+.

> **Important for the PN532:** the two small switches must be set to I²C: **switch 1 ON, switch 2 OFF**. Otherwise the reader is not found.

### Battery (optional)

With a battery, the scale also runs without a USB cable. Connect the battery to the **BAT** connector of the display, with the switch in the positive wire.

> **Warning:** Before plugging it in, compare plus and minus with the labels on the display. Battery plugs are wired differently depending on the seller, and a battery connected the wrong way round can destroy the display.

The battery charges over the USB cable, but **only while the switch is on**. A flash in the battery symbol shows that it is charging, a check mark shows that it is full. The check mark appears about five minutes after charging ends. If a plug appears instead, the scale runs on USB only and the switch is off. The display charges with just under 300 mA, so an empty 3000 mAh battery takes more than 10 hours.

Only use a battery with a built-in protection circuit. How long one charge lasts has not been measured yet.

## 2. Install the firmware

1. Open the [installation page](https://lycson.github.io/filament-scale-spoolman/) on a PC in **Chrome or Edge**.
2. Connect the display via USB and click **Install**.
3. Choose the port, usually "USB-SERIAL CH340".
4. At "Erase device", tick the box, but **only the first time**. It deletes all settings.

## 3. Set up Wi-Fi and Spoolman

1. On your phone, open the Wi-Fi network **FilamentScale-…**, password **filament123**.
2. If no page opens, enter `192.168.4.1` in the browser.
3. Choose your Wi-Fi and enter its password. The scale restarts.
4. The bottom right of the display now shows its address. Open it in your browser.
5. Under **Settings → Spoolman**, enter the address of your Spoolman, for example `http://192.168.178.5:7912`.

The scale takes its language from your phone during this setup: German for German phones, English for all others. To change it later, use **MENU → Sprache/Language** on the display or **Settings** in the web interface.

## 4. Calibrate

Before this, the scale shows no weight.

1. Tap **CALIBRATE** on the display.
2. Take everything off the scale and tap **Next**.
3. Place the known weight and enter its value with the blue buttons.
4. Wait for "Reading is steady", then tap **Save**.

## Weighing spools

1. Place the spool. The display shows "Align the tag".
2. Turn the spool slowly until the tag is found. You have 30 seconds.
3. Let go. After a few seconds it says "Saved".
4. Remove the spool.

Sometimes the scale deliberately does not save by itself, for example if the spool is more than 50 g heavier than in Spoolman. Check the value, then tap **WEIGH**. If the weight is less than the empty spool, the scale asks before saving.

**SPOOL** shows the storage location, print temperature, remaining filament, empty weight and last use from Spoolman for the detected or last weighed spool.

### Adding a new spool

1. Stick a tag on the spool and place it on the scale.
2. Tap **ASSIGN**.
3. If the spool is already in Spoolman, pick it from the list. Otherwise tap **NEW SPOOL**.
4. For a new spool, edit the **spool** in Spoolman and replace "New spool" with the right filament.

The filament "New spool" is only a placeholder. Do not rename it. As long as it is set, the spool cannot be weighed.

### Storing sealed spools

A spool that is still sealed does not have to go on the scale:

1. With the scale empty, tap **READ TAG** and hold only the tag to the reader.
2. Tap **ASSIGN** and pick or create the spool as described above.
3. Put the tag with the spool. Nothing is weighed, and the spool stays full in Spoolman.

### The empty weight must be right

The scale subtracts the weight of the empty spool that is stored in Spoolman. This value is sometimes wrong: for one ANYCUBIC spool it said 127 g, but it actually weighed 212 g. Weigh an empty spool once and enter the value at the filament in Spoolman.

### Without an NFC reader

Place the spool, tap **CHOOSE SPOOL**, pick the spool and send.

## Settings

On the display under **MENU**: calibration, automatic weighing, brightness, display timeout, status LED, decimal place, language and restart. Wi-Fi, Spoolman and updates are in the web interface under **Settings**.

**Updates:** under **Settings → Firmware update**, click **Check for updates**. Wi-Fi and calibration are kept.

## If something does not work

If there is a problem, an orange line appears at the top of the display:

![Orange line: Spoolman not responding, weighings are kept](docs/bilder/stoerung-en.png)

| Problem | Solution |
| --- | --- |
| No port shows up on the PC | Try another USB cable. If that does not help, install the CH340 driver. |
| No NFC reader | Check the two switches on the PN532 (1 ON, 2 OFF), then the wires. Then **MENU → Info → FIND NFC**. |
| Load cell not responding | Check the wires between the display and the HX711. |
| "Zero is off" | Empty the scale and tap **TARE**. |
| Weight is completely wrong | Calibrate again under **MENU → Calibrate scale**. Make sure the load cell does not touch anything. |
| Remaining filament is wrong | Check the empty weight in Spoolman. |
| "No tag found" | Turn the tag closer to the reader and tap **SEARCH**. Metal between tag and reader interferes. |
| Spoolman not responding | Check the address in the settings. The weighings are sent later. |
| No Wi-Fi after a power cut | Wait one or two minutes, the scale reconnects by itself. |
| "Weigh again" | The remaining filament was changed in Spoolman meanwhile. Place the spool again. |

## Security

The web interface has no login. Anyone in your Wi-Fi can open it. Do not expose the scale to the internet.

## More

- [Changelog](CHANGELOG.md)
- [Build and publish it yourself](docs/entwicklung.md) (German)
- [Use with Spulenwerk or only an SD card](docs/spulenwerk.md) (German)

## Credits and license

The original firmware is by [e2mars82](https://github.com/e2mars82/Filament-Waage). The Spoolman logo is © 2023 Daniel Hultgren. Everything is under the [MIT license](LICENSE). This project is not officially part of Spoolman.
