# Filamentwaage für Spoolman

[English](README.md) · **Deutsch**

Rolle auflegen, kurz warten, fertig: Die Waage erkennt die Rolle an ihrem NFC-Tag, wiegt sie und trägt den Rest in [Spoolman](https://github.com/Donkie/Spoolman) ein.

![Fertig aufgebaute Filamentwaage mit Auflage links und Display rechts](docs/bilder/waage.jpg)

![Drei Anzeigen der Waage: erst kalibrieren, unbekannten Tag zuordnen, Rolle gewogen](docs/bilder/anzeige.png)

- **Ohne Tippen wiegen:** Das Gewicht wird von selbst gespeichert, sobald die Rolle ruhig liegt.
- **Neue Rollen an der Waage anlegen:** unbekannten Tag auflegen und zuordnen.
- **Keine Wiegung geht verloren:** Ist Spoolman nicht erreichbar, merkt sich die Waage den Wert und sendet ihn später.
- **Updates ohne Kabel:** per Knopf in der Weboberfläche.
- **Deutsch und Englisch:** jederzeit umschaltbar.

Die Firmware baut auf der [Filament-Waage von e2mars82](https://github.com/e2mars82/Filament-Waage) auf. Dort wird die Waage mit dem Server Spulenwerk genutzt. Das geht hier weiterhin, siehe [Betrieb mit Spulenwerk](docs/spulenwerk.md).

## Was du brauchst

| Teil | Hinweis |
| --- | --- |
| ESP32-Display E32R35T, 3,5 Zoll | mit Touch, Aufdruck „ESP32-32E 320x480“ |
| Wägezelle bis 5 kg und HX711 | der HX711 ist die kleine Platine für die Wägezelle |
| NFC-Leser PN532 | die Bauform mit den zwei kleinen Schaltern |
| NFC-Tags | einer je Rolle, zum Beispiel NTAG213 oder NTAG215 |
| Spoolman im Heimnetz | getestet mit Version 0.27.1, Adresse mit `http://` |
| Gehäuse aus dem 3D-Drucker | [Modell von e2mars auf MakerWorld](https://makerworld.com/de/models/3300977-filament-scale-and-filament-manager#profileId-3746361), Druckprofil für 3,5 Zoll |
| USB-Datenkabel | ein reines Ladekabel reicht nicht |
| Akku und Schalter (freiwillig) | 3,7-V-LiPo, zum Beispiel 3000 mAh, und ein kleiner Schiebeschalter |
| Gewicht zum Kalibrieren | genau bekannt, am besten 500 g bis 1 kg |

Eine SD-Karte brauchst du mit Spoolman nicht. Auch ohne NFC-Leser funktioniert die Waage, dann wählst du die Spule am Display aus.

## 1. Anschließen

**Vorher den USB-Stecker ziehen.** Ist ein Akku angeschlossen, auch den Schalter ausschalten. Sonst steht das Display weiter unter Strom.

![Verdrahtung von Display, HX711, Wägezelle, PN532 und Akku mit Schalter](docs/bilder/verdrahtung.svg)

| Von | Anschluss | An das Display |
| --- | --- | --- |
| PN532 | VCC | 3,3 V |
| PN532 | GND | GND |
| PN532 | SDA | IO32 |
| PN532 | SCL | IO25 |
| HX711 | VCC | 3,3 V |
| HX711 | GND | GND |
| HX711 | SCK (auch CLK) | IO21 |
| HX711 | DT (auch DOUT) | IO39 |

Auf deinen Platinen können die Anschlüsse anders angeordnet sein. Es zählt die Beschriftung.

Die Wägezelle kommt an den HX711: Rot an E+, Schwarz an E−, Weiß an A−, Grün an A+.

> **Wichtig beim PN532:** Die zwei kleinen Schalter müssen auf I²C stehen: **Schalter 1 auf ON, Schalter 2 auf OFF**. Sonst wird der Leser nicht gefunden.

### Akku (freiwillig)

Mit einem Akku läuft die Waage auch ohne USB-Kabel. Der Akku kommt an den Anschluss **BAT** des Displays, der Schalter in die Plusleitung.

> **Achtung:** Vor dem Einstecken Plus und Minus mit der Beschriftung am Display vergleichen. Die Stecker sind je nach Händler unterschiedlich belegt, und ein falsch gepolter Akku kann das Display zerstören.

Geladen wird über das USB-Kabel, aber **nur bei eingeschaltetem Schalter**. Ein Blitz im Akkusymbol zeigt das Laden an, ein Haken den vollen Akku. Der Haken kommt etwa fünf Minuten nach dem Ladeende. Erscheint stattdessen ein Stecker, läuft die Waage nur über USB und der Schalter steht auf Aus. Das Display lädt mit knapp 300 mA, ein leerer Akku mit 3000 mAh braucht also über 10 Stunden.

Nimm nur einen Akku mit eingebauter Schutzschaltung. Wie lange eine Ladung reicht, ist noch nicht gemessen.

## 2. Firmware aufspielen

1. Die [Installationsseite](https://lycson.github.io/filament-scale-spoolman/) am PC in **Chrome oder Edge** öffnen.
2. Das Display per USB anschließen und auf **Installieren** klicken.
3. Den Anschluss wählen, meist „USB-SERIAL CH340“.
4. Bei „Erase device“ den Haken setzen, aber **nur beim ersten Mal**. Er löscht alle Einstellungen.

## 3. WLAN und Spoolman einrichten

1. Mit dem Handy das WLAN **FilamentScale-…** öffnen, Passwort **filament123**.
2. Öffnet sich keine Seite, im Browser `192.168.4.1` eingeben.
3. Dein WLAN auswählen und das Passwort eintragen. Die Waage startet neu.
4. Unten rechts auf dem Display steht jetzt ihre Adresse. Diese im Browser öffnen.
5. Unter **Einstellungen → Spoolman** die Adresse deines Spoolman eintragen, zum Beispiel `http://192.168.178.5:7912`.

Die Sprache übernimmt die Waage bei dieser Einrichtung vom Handy. Später änderst du sie am Display unter **MENUE → Sprache/Language** oder im Browser unter **Einstellungen**.

## 4. Kalibrieren

Vorher zeigt die Waage kein Gewicht an.

1. Am Display auf **KALIBRIEREN** tippen.
2. Alles von der Waage nehmen und auf **Weiter** tippen.
3. Das bekannte Gewicht auflegen und mit den blauen Tasten einstellen.
4. Warten, bis „Messwert ruhig“ erscheint, dann **Speichern**.

## Rollen wiegen

1. Die Rolle auflegen. Das Display zeigt „Tag ausrichten“.
2. Die Rolle langsam drehen, bis der Tag erkannt ist. Dafür sind 30 Sekunden Zeit.
3. Loslassen. Nach ein paar Sekunden steht dort „Gespeichert“.
4. Die Rolle abnehmen.

Manchmal speichert die Waage mit Absicht nicht von selbst, etwa wenn die Rolle über 50 g schwerer ist als in Spoolman. Dann prüfst du den Wert und tippst auf **WIEGEN**. Liegt weniger auf als die leere Spule wiegt, fragt die Waage vor dem Speichern nach.

**SPULE** zeigt zur erkannten oder zuletzt gewogenen Spule Lagerort, Drucktemperatur, Rest, Leergewicht und letzte Benutzung aus Spoolman.

### Eine neue Rolle anlegen

1. Einen Tag auf die Rolle kleben und sie auflegen.
2. Auf **ZUORDNEN** tippen.
3. Steht die Spule schon in Spoolman, wählst du sie aus der Liste. Sonst tippst du auf **NEUE SPULE**.
4. Bei einer neuen Spule in Spoolman die **Spule** bearbeiten und statt „Neue Rolle“ das richtige Filament wählen.

Das Filament „Neue Rolle“ ist nur ein Platzhalter. Benenne es nicht um. Solange es eingetragen ist, lässt sich die Spule nicht wiegen.

### Verpackte Rollen einlagern

Eine noch eingeschweißte Rolle muss nicht auf die Waage:

1. Bei leerer Waage auf **TAG LESEN** tippen und nur den Tag an den Leser halten.
2. Auf **ZUORDNEN** tippen und die Spule wie oben auswählen oder neu anlegen.
3. Den Tag zur Rolle legen. Gewogen wird dabei nichts, in Spoolman bleibt die Spule voll.

### Das Leergewicht muss stimmen

Die Waage zieht das Gewicht der leeren Spule ab, das in Spoolman eingetragen ist. Dieser Wert ist manchmal falsch: Bei einer ANYCUBIC-Spule standen dort 127 g, gewogen waren es 212 g. Wiege deshalb einmal eine leere Spule und trage den Wert beim Filament in Spoolman ein.

### Ohne NFC-Leser

Rolle auflegen, **SPULE WAEHLEN** tippen, die Spule aussuchen und senden.

## Einstellungen

Am Display unter **MENUE**: kalibrieren, automatisches Wiegen, Helligkeit, Abschaltzeit, Status-LED, Nachkommastelle, Sprache und Neustart. WLAN, Spoolman und Updates stehen in der Weboberfläche unter **Einstellungen**.

**Updates:** unter **Einstellungen → OTA-Firmware-Update** auf **Nach Update suchen** klicken. WLAN und Kalibrierung bleiben erhalten.

## Wenn etwas nicht klappt

Bei einer Störung erscheint oben im Display eine orange Zeile:

![Orange Zeile: Spoolman antwortet nicht, Wiegungen gemerkt](docs/bilder/stoerung.png)

| Problem | Lösung |
| --- | --- |
| Am PC erscheint kein Anschluss | Anderes USB-Kabel nehmen. Hilft das nicht, den Treiber für den CH340 installieren. |
| NFC-Leser fehlt | Die zwei Schalter am PN532 prüfen (1 ON, 2 OFF), dann die Kabel. Danach **MENUE → Info → NFC SUCHEN**. |
| Wägezelle antwortet nicht | Kabel zwischen Display und HX711 prüfen. |
| „Nullpunkt falsch“ | Waage leeren und auf **TARA** tippen. |
| Gewicht ist völlig falsch | Neu kalibrieren unter **MENUE → Waage kalibrieren**. Prüfen, ob die Wägezelle nirgends anstößt. |
| Rest der Rolle stimmt nicht | Das Leergewicht in Spoolman prüfen. |
| „Kein Tag gefunden“ | Den Tag näher an den Leser drehen und **SUCHEN** tippen. Metall zwischen Tag und Leser stört. |
| Spoolman antwortet nicht | Adresse in den Einstellungen prüfen. Die Wiegungen werden nachgesendet. |
| WLAN weg nach Stromausfall | Ein bis zwei Minuten warten, die Waage verbindet sich von selbst. |
| „Neu wiegen“ | In Spoolman hat sich der Rest inzwischen geändert. Die Rolle noch einmal auflegen. |

## Sicherheit

Die Weboberfläche hat keine Anmeldung. Jeder in deinem WLAN kann sie öffnen. Gib die Waage deshalb nicht ins Internet frei.

## Mehr

- [Änderungen](CHANGELOG.md) (Englisch)
- [Selbst bauen und veröffentlichen](docs/entwicklung.md)
- [Betrieb mit Spulenwerk oder nur mit SD-Karte](docs/spulenwerk.md)

## Dank und Lizenz

Die ursprüngliche Firmware stammt von [e2mars82](https://github.com/e2mars82/Filament-Waage). Das Spoolman-Logo ist © 2023 Daniel Hultgren. Alles steht unter der [MIT-Lizenz](LICENSE). Dieses Projekt gehört nicht offiziell zu Spoolman.
