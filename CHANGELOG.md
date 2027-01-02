# Changelog

All versions are based on the firmware 6.7 by e2mars82. Its own changes are listed in [docs/spulenwerk.md](docs/spulenwerk.md#änderungen-seit-58) (German).

| Version | What is new |
| --- | --- |
| **spoolman21** | **READ TAG** reads a tag without a spool on the scale and never weighs, for example for sealed spools. **SPOOL** shows storage location, print temperatures, remaining filament and last use from Spoolman. A weight below the empty spool is no longer saved automatically, and **WEIGH** asks first. Fixes restarts with many spools; tested with about 200. |
| spoolman20 | A check mark in the battery symbol shows that the battery is full. While charging, only the flash is shown, because the charge level cannot be measured during that time. |
| spoolman19 | A flash in the battery symbol shows that the battery is charging. A plug appears instead when USB is connected but the battery is switched off. |
| spoolman18 | Messages on the settings page are always visible. "Update time now" waits for the time server, and an outdated time no longer stays on the page. |
| spoolman17 | Clearer text for the time server. |
| spoolman16 | Display, web interface and README are also available in English. The settings page always loads completely. |
| spoolman15 | Single-digit weights are aligned correctly when showing whole grams. |
| spoolman14 | Calm weight display without flicker. Changes below 0.3 g are not shown, the exact value is saved. |
| spoolman13 | Installation in the browser and updates with one button. After an interrupted or damaged update, the old version keeps running. |
| spoolman12 | The scale reconnects to Wi-Fi by itself after a power cut. |
| spoolman11 | Orange line for problems with Wi-Fi, Spoolman, load cell or NFC reader. |
| spoolman10 | Weighing is locked until the scale is calibrated, and the scale guides you to the calibration. |
| spoolman9 | Easier first setup, labeled menu. |
| spoolman8 | Color name and large color field for a recognized spool. |
| spoolman7 | Create new spools at the scale. Placed tags are reported to Spoolman. |
| spoolman6 | PN532 with only four wires, without a reset line. |
| spoolman4, 5 | Works without an NFC reader, more accurate touch calibration. |
| spoolman3 | Automatic weighing. |
| spoolman2 | Weighings are kept when Spoolman is offline. Menu and tag assignment on the display. |
| spoolman1 | Direct connection to Spoolman. |
