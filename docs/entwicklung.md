# Selbst bauen und veröffentlichen

## Bauen

Den Projektordner in PlatformIO öffnen oder in der Kommandozeile:

```sh
pio run -e esp32dev                 # nur bauen
pio run -e esp32dev -t upload       # bauen und per USB aufspielen
pio device monitor -b 115200        # Meldungen mitlesen
```

Verwendet wird Arduino-ESP32 über pioarduino 55.03.311. Die Bibliotheken werden beim ersten Bauen geladen. Die Datei `.pio/build/esp32dev/firmware.bin` lässt sich auch ohne Kabel unter **Einstellungen → OTA-Firmware-Update** hochladen.

Selbst gebaute Firmware zeigt keinen Knopf „Nach Update suchen“, weil ihr die Update-Adresse fehlt. Wer ihn möchte, setzt beim Bauen die Umgebungsvariable `UPDATE_URL` auf die eigene Installationsseite.

## Veröffentlichen

Einmalig im GitHub-Projekt unter **Settings → Pages** als Quelle **GitHub Actions** wählen. Danach für jede neue Version:

1. `FIRMWARE_VERSION` in `include/Config.h` erhöhen und [CHANGELOG.md](../CHANGELOG.md) ergänzen.
2. Die Änderung nach `main` übertragen. GitHub baut sie zur Probe.
3. **Actions → Firmware → Run workflow** starten. Erst das stellt die Installationsseite online.

`python tools/make_site.py` erzeugt nach dem Bauen dieselbe Seite lokal im Ordner `site/`.

## Aufbau des Spoolman-Teils

| Datei | Aufgabe |
| --- | --- |
| `src/Spoolman.cpp` | Verbindung zu Spoolman, Zwischenspeicher für Wiegungen |
| `src/AutoWeigh.cpp` | automatisches Wiegen, TAG LESEN ohne Rolle und Plausibilitätsprüfung |
| `src/Charging.cpp` | erkennt an der Akkuspannung, ob geladen wird und ob der Akku voll ist |
| `src/DisplayMenu.cpp` | Menü, Kalibrieren, Spulenauswahl und Spulendaten am Display |
| `src/web/SpoolmanPages.h` | Startseite und Einstellungen für Spoolman |
| `tools/`, `installer/` | Installationsseite |

- Rollen werden über die Hardware-UID des Tags zugeordnet. Ältere Spoolman-Versionen ohne Tag-Schnittstelle bekommen dafür das Zusatzfeld `nfc_id`. Tags werden nicht beschrieben.
- Der Zwischenspeicher liegt im Flash und übersteht Stromausfälle. Je Spule zählt die neueste Wiegung, höchstens 100 Spulen.
- Freien Speicher immer mit `usableHeap()` prüfen. `ESP.getFreeHeap()` zählt rund 33 KB mit, die für Texte und Listen nicht nutzbar sind. Mit 205 Testspulen blieben etwa 55 KB frei, im Tiefpunkt 23 KB.
- Die Anschlüsse stehen in `boards/E32R35T_E32N35T.h`, alle übrigen Werte in `include/Config.h`.

## Texte und Sprachen

- **Display und Meldungen:** Beide Sprachen stehen direkt im Code, zum Beispiel `tr("Zurueck","Back")`. Die Schrift am Display kennt keine Umlaute.
- **Weboberfläche:** Die Seiten bleiben deutsch. `src/web/LanguageWeb.h` enthält ein Wörterbuch, das die Texte im Browser austauscht. Wer einen deutschen Text ändert, muss ihn dort mit ändern.
