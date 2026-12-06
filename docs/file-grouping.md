# Dateigruppierung in Nemo

## Bedienung

Unter **Ansicht → Gruppieren nach** und im Kontextmenü einer freien Fläche stehen
**Keine**, **Änderungsdatum**, **Erstellungsdatum**, **Dateityp**, **Dateigröße**,
**Anfangsbuchstabe** und **Dateiendung** zur Auswahl. Der Punkt markiert den
aktiven Modus. **Keine** ist die Voreinstellung. Die Gruppenreihenfolge lässt
sich separat umkehren. Die normale Sortierung gilt innerhalb jeder Gruppe.

Ein Klick auf die Überschrift klappt die Gruppe auf oder zu. Die beiden
Menüaktionen für alle Gruppen gelten für die aktuelle Ansicht.

| Taste | Funktion im Dateibereich |
| --- | --- |
| Strg + Umschalt + ↓ oder ↑ | Nächste oder vorherige Gruppenüberschrift fokussieren |
| Eingabe oder Leertaste | Fokussierte Gruppe auf- oder zuklappen |
| ← oder → | Fokussierte Gruppe zu- oder aufklappen |
| Esc | Gruppenfokus verlassen |

Unter **Bearbeiten → Einstellungen → Ansichten → Gruppierung** stehen die
Standardgruppierung, das Merken pro Ordner, die Objektanzahl und das Merken
der auf- und zugeklappten Gruppen. Die Objektanzahl lässt sich direkt
umschalten. Die Vorgaben für das Laden gelten beim nächsten Öffnen des
Ordners. Der Wechsel der Ansicht im selben Tab übernimmt den aktuellen Zustand
auch bei abgeschalteter Speicherung. Die gespeicherten Werte bleiben beim
Abschalten der Speicherung erhalten.

## Daten und Verhalten

- Gruppiert werden die direkten Einträge der Ansicht. Aufgeklappte Unterordner
  in der Liste behalten ihre Baumstruktur. Die Gruppierung ändert weder Pfade
  noch Dateiinhalte. Sie legt keine Verzeichnisse im betrachteten Ordner an.
- Die Überschriften haben kein Dateiobjekt. Eingeklappte Einträge verlassen
  das Auswahlmodell. Beim Aufklappen bleiben sie abgewählt. Strg+A, die
  Schnellauswahl und Dateiaktionen erfassen die sichtbaren Dateien.
- Die Liste verwendet eigene, nicht auswählbare Kopfzeilen. Die Symbolansicht
  richtet Symbole automatisch unter den Überschriften aus. Die Kompaktansicht
  füllt je Gruppe Spalten von oben nach unten und scrollt zwischen den Gruppen
  vertikal. Ohne Gruppierung gilt wieder das normale Layout.
- Die Datumseinteilung vergleicht lokale Kalendertage in der Reihenfolge der
  angezeigten Zeiträume. Gestern hat zum Beispiel auch am 1. Januar Vorrang.
  Der Wochenanfang folgt unter glibc der Locale, sonst gilt Montag. Offene
  Datumsansichten prüfen etwa alle 30 Sekunden den Tageswechsel. Fehlende
  Zeitstempel und zukünftige Kalendertage erscheinen unter „Unbekannt“.
  Beim Erstellungsdatum zählt der vom Dateisystem gemeldete Geburtszeitpunkt.
- Der Dateityp folgt dem von Nemo und GIO gemeldeten MIME-Typ. Spezifische
  Formate haben Vorrang vor generischem Text. Unbekannte Typen landen in
  „Sonstige Dateien“. Ordner und unbekannte Dateigrößen haben eigene Gruppen.
  Die Größenberechnung liest den vorhandenen Bytewert ohne Ordnerdurchlauf.
- Die Namensschlüssel verwenden Unicode-Casefolding und Normalisierung.
  Führende Punkte werden beim Anfangsbuchstaben übergangen. Die Endung ist
  der letzte nicht leere Teil nach einem Punkt. `.bashrc`, `name.` und
  Ordner gelten als endungslos, `.config.JSON` gehört zu JSON.
- Im Ordner speichert Nemo unter `metadata::nemo-grouping` die Gruppierungsart,
  die Richtung und stabile Schlüssel eingeklappter Gruppen als GVariant
  `(sbas)`. Für den lokalen GIO-Treiber ohne GVfs, nichtlokale Orte und
  Nemos eigenen Verlauf dient `org.nemo.preferences grouping-locations`
  als benutzerspezifischer Ersatz. Der Schlüssel ist der SHA-256-Wert der URI.
  Bei einem Umbenennen des Ordners folgt dieser Ersatz dem alten Pfad.
- Ohne Gruppierung bleibt der Gruppenindex unangelegt. Bei Änderungen werden
  die bisherige und die neue Gruppe aktualisiert. Die Ansicht gleicht ihre
  Überschriften am Ende des Ereignisblocks ab. Der Wechsel des Kriteriums
  und der Tageswechsel erfordern eine Neueinteilung der betreffenden Ansicht.

## Geänderte Dateien

Die Pfade beziehen sich auf den Projektordner `/var/www/html/nemo`.

| Dateien | Aufgabe |
| --- | --- |
| `src/nemo-grouping.c`, `src/nemo-grouping.h` | Modusnamen, Kalender, Größen, MIME-Gruppen und Unicode-Schlüssel |
| `src/nemo-view-groups.c`, `src/nemo-view-groups.h` | Gemeinsamer Index, Menüaktionen, Zustandsverwaltung, Tastatur und GTK-Zeichnung |
| `src/nemo-view.c`, `src/nemo-view.h` | Laden, Filtern, Dateiänderungen, Auswahl und Lebensdauer der Ansicht |
| `src/nemo-list-model.c`, `src/nemo-list-model.h`, `src/nemo-list-view.c` | Kopfzeilen, Sortierung, Auswahl und Mausbedienung der Liste |
| `src/nemo-icon-view.c`, `src/nemo-icon-view-container.c` | Anordnung, Scrollen und Bedienung der Symbol- und Kompaktansicht |
| `libnemo-private/nemo-icon-container.c`, `libnemo-private/nemo-icon-private.h`, `libnemo-private/nemo-icon.h`, `src/nemo-icon-view-grid-container.c` | Scrollbereich, Auswahlcache und direkte Listenverweise beim Entfernen von Symbolen |
| `eel/eel-canvas.c`, `eel/eel-canvas.h` | Direktes Entfernen des Canvas-Elements über seinen Listenknoten |
| `libnemo-private/nemo-metadata.c`, `libnemo-private/nemo-metadata.h` | Registrierung des Metadatenschlüssels |
| `libnemo-private/nemo-global-preferences.h`, `libnemo-private/org.nemo.gschema.xml` | GSettings-Schlüssel und Vorgaben |
| `gresources/nemo-directory-view-ui.xml`, `gresources/nemo-file-management-properties.glade`, `src/nemo-file-management-properties.c` | Beide Menüs und Einstellungsseite |
| `po/de.po` | Deutsche Texte, eigener Übersetzungskontext für Gruppennamen |
| `src/meson.build`, `test/meson.build`, `test/test-nemo-grouping.c` | Einbindung in beide Programme und automatisierte Tests |
| `docs/file-grouping.md` | Bedienung, Implementierung und Prüfprotokoll |

## Build und Tests am 6. Dezember 2026

Der separate Build unter `/tmp/nemo-groups.tI05I4ke/build` enthält Nemo und
Nemo Desktop. Es gab keine Systeminstallation und keinen Austausch der
laufenden Nemo-Instanz. Die lokale Entwicklungsumgebung stellte zusätzliche
Header und Werkzeuge bereit. Die optionalen Meson-Schalter `video_preview`,
`exif` und `xmp` waren für diesen Build ausgeschaltet.

Mit vorhandenen Entwicklungsabhängigkeiten lassen sich die Prüfungen vom
Projektordner aus in einem neuen Build-Verzeichnis wiederholen.

```sh
d=$(mktemp -d)
meson setup "$d/build" --prefix=/usr --localedir="$d/locale" \
    --libexecdir="$d/build/src" -Dvideo_preview=false -Dexif=false -Dxmp=false
mkdir -p "$d/schemas"
glib-compile-schemas --strict --targetdir="$d/schemas" libnemo-private
po/build-local-catalog.sh "$d/locale"
ninja -C "$d/build" src/nemo src/nemo-desktop
NO_AT_BRIDGE=1 GIO_USE_VFS=local xvfb-run -a meson test -C "$d/build" \
    --print-errorlogs Grouping Typeahead 'Scroll views' 'Nemo history' 'Text viewers'
```

Alle fünf ausgewählten Meson-Testgruppen mit insgesamt 14 Einzelfällen
bestanden. Die sechs Tests unter `Grouping` decken Modusnamen, alle
Datumsgruppen, Wochenanfang, Jahreswechsel, Schalttag, Sommerzeit in Berlin,
Größengrenzen einschließlich der Nachbarwerte, alle 13 Typgruppen,
normalisierte Umlaute, versteckte Dateien und kollisionsfreie Schlüssel ab.

Die zusätzlichen GUI-Prüfungen liefen mit temporären Testdaten, eigenem
Benutzerprofil, eigener D-Bus-Sitzung und Xvfb. Die Messskripte und
Testprofile liegen außerhalb des Quellbaums.

| Prüfung | Beobachtung |
| --- | --- |
| Liste, Symbole und Kompakt | Alle sechs Kriterien und „Keine“ umgeschaltet. Reihenfolge umgekehrt, Gruppen einzeln und gemeinsam auf- und zugeklappt. |
| Leerer Ordner und laufende Änderungen | Keine leeren Überschriften. Anlegen, Umbenennen, Entfernen und Einblenden versteckter Dateien in allen drei Ansichten geprüft. |
| Auswahl | Von 13 markierten Einträgen blieben nach dem Einklappen zweier Ordner 11 übrig. Beim Umbenennen in eine eingeklappte Gruppe blieb keine Datei markiert. |
| Speichern | GVfs-Metadaten und GSettings-Ersatz nach Neustart geprüft. Ordnerwechsel und Ansichtswechsel bei ausgeschalteter Speicherung geprüft. |
| Datumswechsel | Nur der Testprozess erhielt ein simuliertes Folgedatum. Alle 13 Einträge wechselten im offenen Fenster von „Heute“ zu „Gestern“. |
| Darstellung | Adwaita hell und dunkel, zweifache GTK-Skalierung und vergrößerte Schrift. Deutsche Menüs und Einstellungen im Testfenster geprüft. |
| Bestehende Funktionen | K/Ku-Schnellauswahl, alle 21 Mausradstufen in beide Richtungen, benutzerdefinierte Stufen, Verlauf mit Öffnen und Entfernen sowie gespeicherte Programme einschließlich PHP und Zurücksetzen geprüft. |
| Dateibedienung | Spaltensortierung, aufgeklappter Unterordner, Anheften, Drag-and-drop in einen Ordner, F2, Kopieren, Ausschneiden, Einfügen, Rückgängig und Wiederholen mit Testdateien geprüft. |
| Fenster | Tabs, F3 und F7 geöffnet und geschlossen. Der Wechsel per Strg + Mausrad erhielt die Gruppierung und die Auswahl. |

### Messung mit 10.013 sichtbaren Einträgen

Der letzte Durchlauf verwendete einen lokalen Testordner mit 10.000 zusätzlich
erzeugten Dateien und 13 weiteren Einträgen. Vor dem Zuklappen waren alle
Einträge markiert, danach in jeder Ansicht null. Die Laufzeiten wurden im
GTK-Prozess vom Aufruf der Menüaktion bis zu ihrer Rückkehr gemessen.

| Ansicht | Dateityp zu Anfangsbuchstabe | Alle zuklappen | Alle aufklappen |
| --- | ---: | ---: | ---: |
| Liste | 28 ms | 40 ms | 63 ms |
| Symbole | 48 ms | 100 ms | 13 ms |
| Kompakt | 28 ms | 160 ms | 13 ms |

### Grenzen der Prüfung

- Die Zeit bis zum fertig gezeichneten Fenster kommt hinzu. Beim erneuten
  Aufbau aller 10.013 Symbole war die nächste Aktion im Test teils erst
  nach rund einer Sekunde sichtbar. Die Messwerte stammen aus einem
  einzelnen lokalen Durchlauf. Netzlaufwerke, große Vorschaubilder und
  tausende unterschiedliche Endungen können sich anders verhalten.
- Die Ansicht versucht die erste sichtbare Datei beim Umgruppieren zu
  erhalten. Bei veränderter Zeilenhöhe, fehlendem Anker oder einem reinen
  Überschriftenbereich kann sich die Scrollposition verschieben.
- Die GUI-Prüfungen liefen unter X11. Eine echte Cinnamon- oder
  Wayland-Sitzung, sämtliche Erweiterungen, individuelle Nemo-Aktionen,
  alle Vorschauformate und Screenreader wurden nicht vollständig geprüft.
- Bei der Pfadeingabe über Strg+L meldete GTK im virtuellen Bildschirm
  gelegentlich eine noch ausstehende Größenberechnung in `gtk_widget_draw`.
  Dieselbe Meldung trat im Kontrolllauf mit dem vorherigen Nemo-Build auf.
  Die Ordnerwechsel und die Prüfung der gespeicherten Zustände gelangen.
  Der lokale GIO-Treiber meldete außerdem fehlende Unterstützung für
  reguläre Nemo-Metadaten. Die Gruppierung nutzte dort den geprüften Ersatz.
