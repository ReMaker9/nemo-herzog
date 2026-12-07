# Zuletzt verwendet

Das Uhrensymbol in der Seitenleiste öffnet den Verlauf im aktuellen Reiter.
Jeder Reiter und jede Hälfte der geteilten Ansicht (F3) behält den eigenen
Filter beim Wechsel zu einem anderen Ordner und bei der Rückkehr. Ein neuer
Reiter beginnt mit **Alle**. Ein direkter Aufruf von `recent:///` wählt
**Systemweit**, sofern der Dienst verfügbar ist.

| Filter | Angezeigte Einträge | „Angezeigten Verlauf leeren“ entfernt |
| --- | --- | --- |
| Alle | In Nemo geöffnete Dateien und besuchte Ordner, die neuesten zuerst | Den gesamten eigenen Nemo-Verlauf |
| Ordner | Besuchte Ordner | Nur Ordner aus dem Nemo-Verlauf |
| Dateien | In Nemo geöffnete Dateien | Nur Dateien aus dem Nemo-Verlauf |
| Systemweit | Von Anwendungen an den Desktop gemeldete Einträge | Den gemeinsamen Desktop-Verlauf des angemeldeten Benutzers |

Mit **Umschalt+Tab** gelangt der Fokus aus der Dateiansicht auf den aktiven
Filter. **←** und **→** wechseln den Filter. **Tab**, **Eingabe** oder **Esc**
führen zurück zur Dateiansicht. Bei wenig Platz bleiben die Symbole, Tooltips
und Namen für Hilfstechnologien verfügbar.

Der Verlauf startet in der Listenansicht. Die zuletzt gewählte Listen-, Symbol-
oder Kompaktansicht bleibt pro Benutzer über Ordnerwechsel und Neustarts
hinweg erhalten. Alle vier Filter teilen sich die Ansicht und die Gruppierung.
Die Filterauswahl bleibt pro Reiter und Fensterhälfte getrennt. Für die
Gruppierung gelten die Optionen zum Speichern der Gruppierung und des
Aufklappzustands. Die Standardansicht normaler Ordner bleibt unverändert.

Die Listenansicht zeigt standardmäßig Name, zuletzt geöffnet, Speicherort,
Dateityp und Größe. Bereits gewählte Spalten bleiben erhalten. Der Speicherort
unterscheidet gleichnamige Dateien. Bei chronologischer Sortierung entscheidet
der Verlaufszeitpunkt auch dann, wenn sonst Ordner zuerst angezeigt werden.

## Entfernen und Datenschutz

**Entf**, **Umschalt+Entf** und **Aus Verlauf entfernen** entfernen ausschließlich
die ausgewählten Verweise. Ein Rechtsklick auf eine freie Fläche bietet
**Angezeigten Verlauf leeren** an. Die Rückfrage nennt den betroffenen Verlauf.
Die Vorauswahl ist **Abbrechen**. Das Leeren betrifft den gesamten gewählten
Filter, auch bei zusätzlicher Textfilterung. Originale bleiben am Speicherort.

Nemo nutzt weiterhin die benutzereigene Datei
`$XDG_DATA_HOME/nemo/history/recent.ini` (üblicherweise
`~/.local/share/nemo/history/recent.ini`). Das Format bleibt unverändert.
Die Einstellung `org.nemo.preferences recent-days` gilt für diesen Verlauf,
mit 14 Tagen als Vorgabe und einem Bereich von 1 bis 365 Tagen. Die bisherigen
Ausnahmen für den persönlichen Ordner und das Wurzelverzeichnis bleiben erhalten.
Wie bisher beendet der Cinnamon-Datenschutzschalter die Aufzeichnung und
entfernt bei Deaktivierung die Einträge des eigenen Verlaufs.

**Systemweit** verwendet den GVfs-Dienst `recent:///` und die
Datenschutzeinstellungen des Desktops. Der Filter ist bei fehlendem Dienst oder
deaktivierter Freigabe gesperrt. Ein Tooltip erklärt den Grund. Die Anwendung
muss das Öffnen an den Desktop melden, damit ein Eintrag hier erscheint.
Der Zeitstempel stammt aus `recent::modified`, dem letzten gemeldeten Update des
Verlaufseintrags. Fehlt er, bleibt der Zeitpunkt unbekannt. Das Änderungsdatum
der Originaldatei dient nie als Ersatz für „Zuletzt geöffnet“.

## Umsetzung

- `NemoPlacesSidebar` bietet einen gemeinsamen Einstieg. `NemoWindowSlot` hält
  den Filter im Speicher und zeigt die verbundenen GTK3-Schaltflächen nur am
  Ort `x-nemo-recent:///`. Die reguläre Sitzungswiederherstellung speichert
  weiterhin lokale Ordner. Der Filter gilt für die Lebensdauer des Reiters.
- `NemoView` beobachtet beide Quellen über die vorhandene Verzeichnisverwaltung.
  Die Filterung aktualisiert die aktuelle Ansicht und die Statusleiste direkt.
  Die Identität der virtuellen Dateien verhindert doppelte Zeilen bei zeitlich
  überlappenden Aktualisierungen.
- `nemo-recent.c` verwendet dieselbe Filterregel für Anzeige und gezieltes Leeren
  des privaten Verlaufs. Für Änderungen am Desktop-Verlauf ist
  `GtkRecentManager` zuständig. Ein Filterwechsel schreibt keine Einträge.
- `NemoFile` wertet die Zeitstempel beider Quellen aus. `NemoListView` passt die
  Spaltentitel im Verlauf an. Die deutschen Texte stehen in `po/de.po`.

## Prüfung im separaten Build

Beide Programme, `nemo` und `nemo-desktop`, wurden mit Meson und Ninja außerhalb
des Quellbaums gebaut. Die lokalen GSettings-Schemata wurden mit
`glib-compile-schemas --strict` und der deutsche Katalog mit
`po/build-local-catalog.sh` erstellt. Es gab keine Systeminstallation.
Die GUI-Tests liefen unter Xvfb auf einem privaten D-Bus mit temporärem
Benutzerverzeichnis, eigenen XDG-Verzeichnissen und Testdateien.

Alle 16 Tests in fünf Gruppen bestanden. Im konfigurierten Build lassen sie
sich mit folgendem Befehl wiederholen.

```sh
NO_AT_BRIDGE=1 GIO_USE_VFS=local xvfb-run -a meson test -C "$BUILD" \
  --print-errorlogs Typeahead 'Scroll views' 'Nemo history' 'Text viewers' Grouping
```

Die ergänzenden Oberflächentests verwendeten für **Systemweit** echtes GVfs.
Für den Test ohne Dienst wurde das lokale GIO-Backend gewählt.

| Prüfung | Ergebnis |
| --- | --- |
| Drei Ansichtsarten × vier Filter | Alle zwölf Kombinationen zeigten die erwarteten Anzahlen. Bei sechs eigenen Einträgen blieben zwei Dateien namens Angebot.txt aus verschiedenen Ordnern getrennt. Alle sechs Einträge ließen sich auswählen. |
| Reihenfolge und Datumsquelle | Dateien und Ordner waren nach Öffnung gemischt. Abweichende Dateizeiten und ein fehlender Systemzeitstempel sind im Test abgedeckt. |
| Öffnen und Wechseln | Beide Verlaufsdateien blieben beim direkten Aufruf und beim Filtern bytegleich. Ansicht und Zoom blieben erhalten. Vor und Zurück übersprangen die Filterwechsel. |
| Aktualisierung | Eine externe GTK-Anwendung ergänzte den Systemverlauf. Neu besuchte Ordner und eine im zweiten Reiter geöffnete Textdatei erschienen im eigenen Verlauf. |
| Bedienung | Getrennte Filter in zwei Reitern und beiden F3-Hälften, schmale Fenster, Pfeiltasten, helle und dunkle GTK-Darstellung sowie Skalierungsfaktor 2 geprüft. |
| Kontextmenü und Entfernen | Ordner ließen sich in neuem Reiter und Fenster öffnen. Entf und Umschalt+Entf entfernten Verweise. Nach Abbruch und nach dem Leeren jedes Filters wurden beide Speicher und alle Originale überprüft. |
| Aufbewahrung und Neustart | Vorgabe 14 Tage, Grenzen 1 und 365 Tage, Datenschutzwechsel, fehlender Dienst und erneuter Start nach Leeren geprüft. Der geleerte Verlauf blieb leer. Gespeicherte lokale Reiter wurden wiederhergestellt. |
| Weitere Funktionen | Präfixauswahl, alle 21 Mausradstufen und eine eingeschränkte Auswahl, Gruppierung, F7 mit markierter Textdatei, Aufruf eines Lesezeichens sowie Auswahl, Änderung und Rücksetzen von Textbetrachtern geprüft. |

Der Testbuild lief ohne optionale Video-, EXIF- und XMP-Unterstützung.
F7 wurde mit der verfügbaren Vorschau geprüft. Ein bereits zuvor beobachteter
GTK-Hinweis zu `gtk_widget_draw` trat beim Aufruf der Adresszeile mit Strg+L
auf. Die Navigation funktionierte dabei. Eine laufende Cinnamon- oder
Wayland-Sitzung, sämtliche Drittanbieter-Erweiterungen und die
Favoritenverwaltung wurden nicht separat getestet.

## Bildschirmaufnahmen mit Testdaten

### Alle

![Gemischte Liste aus Dateien und Ordnern](screenshots/recent-alle.png)

### Ordner

![Besuchte Ordner](screenshots/recent-ordner.png)

### Dateien

![In Nemo geöffnete Dateien](screenshots/recent-dateien.png)

### Systemweit

![Verlauf anderer Anwendungen im dunklen GTK-Theme](screenshots/recent-systemweit.png)
