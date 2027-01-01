"""Stellt nach dem Bauen die Installationsseite im Ordner site/ zusammen."""
import hashlib
import json
import pathlib
import re
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD = ROOT / ".pio" / "build" / "esp32dev"
SITE = ROOT / "site"
CORE = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path.home() / ".platformio"
BOOT_APP0 = CORE / "packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"

# Einzelne Teile statt einer Gesamtdatei: Die Gesamtdatei würde auch den Bereich
# mit WLAN und Kalibrierung überschreiben (0x9000 bis 0xDFFF).
PARTS = [
    (BUILD / "bootloader.bin", 0x1000),
    (BUILD / "partitions.bin", 0x8000),
    (BOOT_APP0, 0xE000),
    (BUILD / "firmware.bin", 0x10000),
]

config = (ROOT / "include" / "Config.h").read_text(encoding="utf-8")
version = re.search(r'FIRMWARE_VERSION\[\] = "([^"]+)"', config).group(1)

firmware = (BUILD / "firmware.bin").read_bytes()
if version.encode() not in firmware:
    sys.exit("firmware.bin passt nicht zur Version %s, bitte neu bauen" % version)

shutil.rmtree(SITE, ignore_errors=True)
shutil.copytree(ROOT / "installer", SITE)
for source, _ in PARTS:
    shutil.copy(source, SITE / source.name)

manifest = {
    "name": "Filamentwaage",
    "version": version,
    "new_install_prompt_erase": True,
    "new_install_improv_wait_time": 0,
    "builds": [{
        "chipFamily": "ESP32",
        "parts": [{"path": s.name, "offset": o} for s, o in PARTS],
        "ota": {"path": "firmware.bin", "md5": hashlib.md5(firmware).hexdigest()},
    }],
}
(SITE / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
print("site/ fertig: Version", version)
