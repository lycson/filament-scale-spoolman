#pragma once

// Englische Weboberfläche: Die Seiten bleiben deutsch, dieses Skript tauscht die
// Texte beim Aufbau und bei jeder Änderung aus. Schlüssel = deutscher Text genau
// wie auf der Seite, Leerraum am Rand zählt nicht.
const char LANGUAGE_JS[] PROGMEM = R"JS((()=>{
window.EN=true;document.documentElement.lang='en';
const T=new Map(Object.entries({
// Startseite
'Filamentwaage':'Filament scale','Einstellungen':'Settings','Lade …':'Loading …',
'Waage noch nicht kalibriert':'Scale not calibrated yet',
'Bis dahin ist das Wiegen gesperrt. Du brauchst etwas mit genau bekanntem Gewicht, am besten 500 g bis 1 kg.':'Weighing is locked until then. You need something with an exactly known weight, ideally 500 g to 1 kg.',
'Tippe am Display auf':'On the display, tap','KALIBRIEREN':'CALIBRATE','und folge den Schritten.':'and follow the steps.',
'Auf der Waage':'On the scale','Gesamt':'Total','Rest laut Spoolman':'Left according to Spoolman',
'Wiegen und in Spoolman speichern':'Weigh and save to Spoolman','In Spoolman öffnen':'Open in Spoolman',
'Zuordnung dieses Tags lösen':'Unassign this tag',
'Dieser Tag ist noch keiner Spule zugeordnet. Welche Spule ist das?':'This tag is not assigned to a spool yet. Which spool is it?',
'Suchen: Nummer, Hersteller, Material, Name':'Search: number, brand, material, name','Spule suchen':'Search spool','Spule':'Spool',
'Tag zuordnen':'Assign tag','Diese Spule wählen':'Choose this spool',
'Noch nicht in Spoolman? Die Waage legt eine neue Spule mit diesem Tag an. Das Filament wählst du danach in Spoolman.':'Not in Spoolman yet? The scale creates a new spool with this tag. You then choose the filament in Spoolman.',
'Neue Spule anlegen':'Create new spool','Offene Wiegungen':'Pending weighings',
'Werden automatisch gesendet, sobald Spoolman wieder erreichbar ist.':'They are sent automatically once Spoolman is reachable again.',
'Zugeordnete Spulen':'Assigned spools','Lade Spulen …':'Loading spools …','Keine passende Spule':'No matching spool',
'Keine Spulen in Spoolman angelegt':'No spools in Spoolman yet',
'Noch keine. Rolle mit NFC-Tag auflegen und zuordnen.':'None yet. Place a spool with an NFC tag and assign it.',
'Wird an Spoolman gesendet …':'Sending to Spoolman …','Unbekannter Tag':'Unknown tag',
'Rolle ohne erkannten Tag. Bitte Spule wählen.':'No tag detected. Please choose the spool.',
'Keine Rolle erkannt.':'No spool detected.','Kein NFC-Leser gefunden. Rolle auflegen und Spule wählen.':'No NFC reader found. Place a spool and choose it here.',
'Ohne NFC gewählt':'Chosen without NFC',
'In Spoolman fehlt das Leergewicht dieser Spule. Der Rest wird sonst um das Spulengewicht zu hoch gespeichert.':'The empty weight of this spool is missing in Spoolman. Without it, the saved remainder is too high by the weight of the spool.',
'In Spoolman fehlt das Anfangsgewicht. Wiegen wird sonst abgelehnt.':'The initial weight is missing in Spoolman. Without it, Spoolman rejects the weighing.',
'Doch eine andere Spule?':'Is it a different spool?','Welche Spule liegt auf?':'Which spool is on the scale?',
'Verwerfen':'Discard','Diese Wiegung verwerfen?':'Discard this weighing?','Waage nicht erreichbar':'Scale not reachable','Vorgang fehlgeschlagen':'Something went wrong',
'Zuordnung in Spoolman lösen? Die Spule selbst bleibt erhalten.':'Unassign the tag in Spoolman? The spool itself is kept.',
'Es liegt weniger auf als die leere Spule wiegt. Wirklich als leer speichern?':'The weight is less than the empty spool. Really save it as empty?',
'Bitte eine Spule auswählen.':'Please choose a spool.',
// Hinweise ohne Spoolman
'Nutzt du Spoolman?':'Do you use Spoolman?',
'Trage die Adresse deines Spoolman-Servers ein, dann speichert die Waage alle Rollen dort. Ohne Spoolman verwaltet sie die Rollen selbst.':'Enter the address of your Spoolman server and the scale saves all spools there. Without Spoolman it manages the rolls itself, but those pages are only available in German.',
'Spoolman einrichten':'Set up Spoolman','Ohne Spoolman arbeiten':'Continue without Spoolman',
'Das angezeigte Gewicht stimmt noch nicht, das Wiegen ist gesperrt. Halte etwas mit genau bekanntem Gewicht bereit (am besten 500 g bis 1 kg), tippe am Display auf':'The weight shown is not correct yet and weighing is locked. Get something with an exactly known weight (ideally 500 g to 1 kg), tap',
// WLAN-Einrichtung
'WLAN einrichten':'Set up Wi-Fi','Wähle dein Netzwerk und gib nur das Passwort ein.':'Choose your network and enter its password.',
'Gefundene WLAN-Netzwerke':'Wi-Fi networks found','Lade Netzwerke…':'Loading networks…','WLAN-Passwort':'Wi-Fi password','Passwort':'Password','Verbinden':'Connect',
'Suche nach WLANs…':'Searching for Wi-Fi networks…','Keine Netzwerke gefunden':'No networks found','Suche fehlgeschlagen':'Search failed',
'Verbindung wird gespeichert, ESP startet neu&hellip;':'Saving, the scale is restarting…',
'Gespeichert, die Waage startet neu. Verbinde dein Handy jetzt wieder mit deinem WLAN und öffne im Browser die Adresse, die unten rechts auf dem Display steht.':'Saved, the scale is restarting. Now connect your phone to your own Wi-Fi again and open the address shown at the bottom right of the display in your browser.',
'Bitte Eingaben prüfen':'Please check your input',
// Einstellungen
'← Zurück zur Rollenverwaltung':'← Back to the start page','WLAN und IP-Adresse':'Wi-Fi and IP address','WLAN':'Wi-Fi','Neues WLAN-Passwort':'New Wi-Fi password',
'Leer lassen: gespeichertes Passwort behalten':'Leave empty to keep the saved password','IP automatisch per DHCP beziehen':'Get the IP address automatically (DHCP)',
'IP-Adresse':'IP address','Subnetzmaske':'Subnet mask','Netzwerk speichern und neu starten':'Save network and restart',
'OTA-Firmware-Update':'Firmware update','Update installieren':'Install update','Eine in PlatformIO erzeugte Datei':'Choose a','auswählen.':'file built with PlatformIO.',
'Datei firmware.bin von Hand hochladen:':'Upload a firmware.bin file by hand:','Nach Update suchen':'Check for updates',
'Selbst gebaute Firmware: Hier gibt es keine automatischen Updates.':'Self-built firmware: no automatic updates here.',
'Suche…':'Searching…','Die Update-Seite ist nicht erreichbar. Hat dieses Gerät Internet?':'The update page is not reachable. Does this device have internet access?',
'Die Waage ist aktuell.':'The scale is up to date.','Neue Version gefunden. Einstellungen und Kalibrierung bleiben erhalten.':'New version found. Settings and calibration are kept.',
'Update wird geladen…':'Downloading update…','Download fehlgeschlagen. Bitte erneut versuchen.':'Download failed. Please try again.',
'Update wird übertragen. Waage nicht ausschalten…':'Transferring update. Do not switch off the scale…','Update fehlgeschlagen. Die bisherige Version läuft weiter.':'Update failed. The previous version keeps running.',
'Übertragen. Die Waage startet neu…':'Transferred. The scale is restarting…','Die Waage meldet sich nicht mit der neuen Version. Bitte Seite neu laden.':'The scale does not report the new version. Please reload the page.',
'Update wird übertragen…':'Transferring update…','Update wird übertragen … Weiterleitung in 20 Sekunden.':'Transferring update … Redirecting in 20 seconds.','Update fehlgeschlagen':'Update failed','Update fehlgeschlagen.':'Update failed.',
'NTP-Zeitserver':'Time server (NTP)','Von diesem Server holt die Waage ihre Uhrzeit.':'The scale gets its time from this server.','Diese Waage ist gekoppelt und bekommt die Uhrzeit von Spulenwerk.':'This scale is paired and gets its time from Spulenwerk.',
'NTP-Server speichern':'Save time server','NTP-Server gespeichert.':'Time server saved.','Speichern fehlgeschlagen.':'Saving failed.','Speichern fehlgeschlagen':'Saving failed',
'Uhrzeit aktualisieren':'Update time now','Zeitserver wird gefragt …':'Asking the time server …','Zeitserver nicht erreichbar.':'Time server not reachable.',
'Kalibriert die Touchpositionen dauerhaft für dieses LCD.':'Calibrates the touch positions of this display permanently.','Touchscreen kalibrieren':'Calibrate touchscreen',
'Die Kalibrierung wird auf dem LCD gestartet.':'The calibration starts on the display.','Bitte die vier Fadenkreuze auf dem LCD nacheinander berühren.':'Please tap the four crosses on the display one after the other.',
'Gewichtsanzeige':'Weight display','Eine Nachkommastelle (z. B. 123,4 g)':'One decimal place (e.g. 123.4 g)','Ganze Gramm (z. B. 123 g)':'Whole grams (e.g. 123 g)','Rundung speichern':'Save rounding','Rundung gespeichert.':'Rounding saved.',
'Beleuchtung nach Minuten ausschalten':'Turn off the backlight after minutes','0 = dauerhaft an. Die erste Berührung weckt nur das Display.':'0 = always on. The first touch only wakes the display.','Anzeigezeit speichern':'Save display time','Gespeichert':'Saved',
'HX711 kalibrieren':'Calibrate HX711','Bekanntes Gewicht auflegen und den berechneten Kalibrierwert eintragen.':'Easier at the display: MENU, then Calibrate scale. Here you can enter a known calibration factor.',
'Kalibrierwert':'Calibration factor','Kalibrierwert speichern':'Save calibration factor','HX711-Kalibrierwert gespeichert und aktiv.':'Calibration factor saved and active.','Ungültiger Kalibrierwert.':'Invalid calibration factor.',
'Adresse deines Spoolman-Servers im Heimnetz. Leer lassen, um ohne Spoolman zu arbeiten.':'Address of your Spoolman server in your home network. Leave empty to work without Spoolman.','Adresse':'Address','Speichern und neu starten':'Save and restart','Status nicht erreichbar':'Status not reachable',
'Filamentverwaltung':'Filament management','Rollen werden in Spoolman verwaltet. Für Spulenwerk zuerst die Spoolman-Adresse entfernen.':'Spools are managed in Spoolman. To use Spulenwerk, remove the Spoolman address first.',
'Mit Spulenwerk koppeln':'Pair with Spulenwerk','Starte das Pairing auch in Spulenwerk unter Geräte. Beide Seiten haben fünf Minuten Zeit.':'Only for the German server Spulenwerk. With Spoolman you do not need this.',
'Speicherstatus nicht erreichbar':'Status not reachable'
}));
const P=[[/^Nr\. (?=\d)/,'No. '],[/ · Rest (?=[\d–])/,' · Left '],[/ g gesamt(?= ·|$)/,' g total'],[/ · Neu wiegen: /,' · Weigh again: '],
[/^(\d+) Netzwerk\(e\) gefunden$/,'$1 network(s) found'],[/^Firmware-Version: /,'Firmware version: '],[/^Installiert:/,'Installed:'],
[/^Version (\S+) installieren$/,'Install version $1'],[/^Fertig\. Version (\S+) läuft\.$/,'Done. Version $1 is running.'],
[/^Gespeichert(: .*)?\. Die Waage startet neu …$/,'Saved$1. The scale is restarting …'],[/^Gespeichert . ESP startet neu\.$/,'Saved, the scale is restarting.'],[/^Update erfolgreich . ESP startet neu\.$/,'Update successful, the scale is restarting.'],
[/^Zeit synchronisiert: /,'Time synchronized: '],[/^Internet: ✓ erreichbar \| Uhrzeit der Waage: /,'Internet: ✓ reachable | Scale time: '],[/^Internet: ✕ nicht erreichbar \| Uhrzeit der Waage: /,'Internet: ✕ not reachable | Scale time: '],
[/^Filamentverwaltung · Lokal · .*$/,'Filament management · Local'],[/^Filamentverwaltung · /,'Filament management · '],[/ · Bearbeitung gesperrt$/,' · Editing locked'],[/^PN532 bereit/,'PN532 ready'],[/^PN532 nicht bereit/,'PN532 not ready']];
const one=s=>{
  const k=s.trim();if(!k)return s;
  let v=T.get(k.replace(/\s+/g,' '));
  if(v===undefined){v=k;for(const[a,b]of P)v=v.replace(a,b)}
  return v===k?s:s.match(/^\s*/)[0]+v+s.match(/\s*$/)[0];
};
const text=n=>{const t=n.parentNode?.nodeName;if(t==='SCRIPT'||t==='STYLE')return;const v=one(n.data);if(v!==n.data)n.data=v};
const attrs=e=>{for(const a of['placeholder','aria-label']){const o=e.getAttribute(a);if(o){const v=one(o);if(v!==o)e.setAttribute(a,v)}}};
const all=n=>{if(n.nodeType===3)text(n);else if(n.nodeType===1){attrs(n);n.childNodes.forEach(all)}};
new MutationObserver(l=>{for(const m of l)if(m.type==='characterData')text(m.target);else m.addedNodes.forEach(all)}).observe(document,{childList:true,subtree:true,characterData:true});
document.addEventListener('DOMContentLoaded',()=>all(document.documentElement));
for(const f of['alert','confirm']){const old=window[f].bind(window);window[f]=m=>old(one(String(m)))}
})())JS";

// Karte ganz oben auf der Einstellungsseite, in beiden Sprachen verständlich.
extern const char SETTINGS_LANGUAGE[] PROGMEM = R"HTML(<script>(()=>{
const section=document.createElement('section');section.className='card';
section.innerHTML='<h2>Sprache / Language</h2><select id="langSel" aria-label="Sprache / Language"><option value="de">Deutsch</option><option value="en">English</option></select>';
document.querySelector('h1').after(section);
const sel=section.querySelector('select');sel.value=window.EN?'en':'de';
sel.onchange=async()=>{
  sel.disabled=true;
  try{if((await fetch('/api/settings/language?lang='+sel.value,{method:'POST',headers:{'X-Setup':'1'}})).ok){location.reload();return}}catch{}
  alert('Speichern fehlgeschlagen');sel.disabled=false;
};
})()</script>)HTML";
