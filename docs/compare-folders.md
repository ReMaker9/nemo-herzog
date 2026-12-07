# Verzeichnisse vergleichen und synchronisieren

1. Mit **F3** die zweite Ansicht öffnen und links und rechts jeweils ein
   Verzeichnis auswählen. Die Pfeile beziehen sich auf die Position im
   Fenster, unabhängig davon, welche Seite den Fokus hat.
2. **Verzeichnisse vergleichen** zeigt das Ergebnis in beiden Ansichten.
   Ein Klick auf die Zusammenfassung öffnet alle relativen Pfade mit Größe,
   Änderungszeit und Status. Die geschätzte Datenmenge bezieht sich auf
   einen beidseitigen Abgleich ohne offene Konflikte.
3. **Verzeichnisse synchronisieren …** öffnet die Richtungs- und Dateiauswahl.
   **Änderungen anzeigen** erstellt die Vorschau. Erst **Auswahl synchronisieren**
   gibt die ausgewählten Vorgänge frei.
4. **Vergleich beenden** entfernt die Markierungen. Beim Wechsel eines
   beteiligten Reiters oder Verzeichnisses endet der Vergleich ebenfalls.

Alle vier Aktionen stehen unter **Ansicht**. Die Werkzeugleiste ist nur bei
geteilter Ansicht sichtbar. Unter **Bearbeiten → Einstellungen → Vergleich**
lassen sich Leiste, Unterverzeichnisse, Änderungsdatum, Dateigröße,
Inhaltsvergleich, versteckte Dateien, Unterschiede, farbliche Hervorhebung
und Ausschlussmuster einstellen. Ohne Leiste öffnet sich die Übersicht
automatisch. Die Abbildungen zeigen künstliche Testdaten.

![F3 mit vorübergehenden Vergleichsspalten](screenshots/compare.png)

## Was der Vergleich aussagt

Der Schnellvergleich ordnet Einträge nach ihrem relativen Pfad einschließlich
Dateiname und Typ zu. Übereinstimmende Metadaten ergeben höchstens
**Vermutlich identisch**. Der exakte Vergleich prüft zunächst die Größe und
liest dann in Blöcken von 64 KiB. Bei gleichem Inhalt gilt die Datei auch
bei abweichendem Datum als identisch. Zeitstempel helfen bei unterschiedlichen
Dateien, die neuere Seite zu erkennen. Die Uhren beider Rechner sollten
übereinstimmen.

Der Status eines gemeinsamen Ordners fasst die berücksichtigten Nachkommen
zusammen. Die Detailansicht zeigt auch verschachtelte Pfade. Symbolische
Verknüpfungen, Spezialdateien, erkannte untergeordnete Einhängepunkte und
nicht lesbare Einträge bleiben ungeprüft. Versteckte Dateien sind anfangs
ausgenommen. Der Vergleich ist eine Momentaufnahme. Bei externen Änderungen
den Vergleich erneut starten.

Muster mit Semikolon trennen, zum Beispiel `*.tmp; *.bak; .git/; node_modules/`.
Die Liste ist anfangs leer. GLib-Muster mit `*` und `?` gelten für den Namen
oder den relativen Pfad. Ein abschließender Schrägstrich beschränkt das Muster
auf Verzeichnisse. Die Filter gelten auf beiden Seiten. Die Synchronisierung
übernimmt die Vorgaben und kann sie für diesen Lauf ändern.

## Vorschau und Konflikte

![Vorschau vor einer Übertragung von links nach rechts](screenshots/sync-preview.png)

| Auswahl | Verhalten |
| --- | --- |
| Links → Rechts oder Rechts → Links | Fehlende und neuere Dateien werden gemäß den Optionen vorgeschlagen. Eine neuere Zieldatei wird bei einem Aktualisierungsversuch zum Konflikt. |
| Beide Richtungen | Jede Datei erhält ihre eigene Richtung. Bei gleicher Zeit werden beide Inhalte auch im schnellen Modus geprüft. Fehlende Dateien gelten als mögliche Kopien. Es gibt keine automatische Löschweitergabe. |
| Linke oder rechte Version übernehmen | Die ausgewählte Version ersetzt nach Bestätigung die Gegenseite. |
| Beide behalten | Die Originale bleiben erhalten. Rechts entsteht eine Kopie mit der Endung `.left`, links eine mit `.right`. Bei einer Namenskollision wird der Lauf angehalten. |
| Überspringen | Beide Originale bleiben unberührt. Bei einem Konflikt zwischen verschiedenen Objekttypen ist nur Überspringen möglich. |

Ein Häkchen steht für einen freigegebenen Vorgang. Auch neu anzulegende
Ordner zählen als Vorgang. Bei einer ausgewählten Datei muss ihr noch
fehlender Elternordner ebenfalls ausgewählt bleiben. Konflikte in der Liste
anklicken und auflösen oder überspringen. Die Vorschau zeigt die gewählten
Aktionen und die geschätzte Datenmenge. Die Synchronisierung verwendet Größe
und Zeit zur Planung, auch wenn einzelne Metadaten beim reinen Vergleich
ausgeblendet sind. Für gleich große Dateien mit identischer Zeit im
Einwegmodus den exakten Vergleich einschalten.

**Löschen ist bei jedem Start ausgeschaltet.** Es steht nur im Einwegmodus
zur Verfügung und erfordert eine zweite Bestätigung. Nemo löscht ausschließlich
einzeln freigegebene reguläre Zieldateien dauerhaft. Leere Verzeichnisse
bleiben stehen. Bei einem unvollständigen Vergleich werden keine Löschungen
vorgeschlagen. Ausgeschlossene und abgewählte Dateien bleiben erhalten.

## Ausführung und Grenzen

- Der Vergleich verwendet GIO und funktioniert ohne rsync. Für Übertragungen
  sucht Nemo das optionale Programm `rsync` im Suchpfad. Auf dem Testsystem
  war Version 3.2.8 vorhanden. Bei fehlendem Programm bietet Nemo die
  vorhandene grafische Installationshilfe und **Erneut prüfen** an.
- GIO kann virtuelle Adressen vergleichen, wenn das Backend Verzeichnislisten
  und Dateizugriffe unterstützt. Die lokale rsync-Ausführung benötigt Linux,
  `/proc/self/fd` und erreichbare Dateisystempfade. Für GVfs muss GIO einen
  lokalen Pfad auf einem FUSE-Dateisystem liefern. Es gibt keinen eingebauten
  SSH-, SMB- oder FTP-Client. Externe Datenträger und eingehängte Freigaben
  verwenden denselben Pfad wie lokale Verzeichnisse.
- Die Vorschau hält die Verzeichnisse über offene Dateideskriptoren fest.
  Identische, ineinander liegende und über symbolische Verweise identische
  Ziele sind gesperrt. Nemo überprüft Verzeichnisidentität und Dateistand
  vor und nach dem rsync-Probelauf. Änderungen erfordern eine neue Vorschau.
  Beim Löschen prüft Nemo zusätzlich die konkrete Datei und das Fehlen
  der Quelle. Eine atomare Sperre gegen parallele Schreibzugriffe während
  der Übertragung gibt es nicht.
- GSubprocess übergibt getrennte Argumente ohne Shell. Pro Richtung erhält
  rsync eine NUL-getrennte Positivliste mit `--files-from` und `--from0`.
  Die Rekursion erfolgt bei der Planung. Das verhindert, dass rsync
  abgewählte Ordnerinhalte nachträglich einbezieht. Umbenannte Kopien bei
  **Beide behalten** sind einzelne rsync-Aufträge. Es gibt kein pauschales
  `--delete` und keine Übernahme von Eigentümern oder Spezialdateien.
- NemoJobQueue, NemoProgressInfo und die bestehende Fortschrittsanzeige
  übernehmen Warteschlange und Abbruch. Geschwindigkeit und Restzeit sind
  Schätzungen. Bei Abbruch erhält rsync ein Interrupt-Signal, Nemo wartet
  auf den Prozess und startet keinen weiteren Auftrag. Bereits übertragene
  Dateien bleiben am Ziel. Es gibt keine Synchronisierungsdatenbank und
  keine automatische Rücknahme.

## Quellcode

| Bereich | Dateien im Projekt |
| --- | --- |
| Neue Vergleichs- und Übertragungslogik | `libnemo-private/nemo-directory-compare.c`, `libnemo-private/nemo-directory-compare.h`, `libnemo-private/nemo-directory-sync.c` |
| Neue GTK-Oberfläche | `src/nemo-compare-dialog.c`, `src/nemo-compare-dialog.h` |
| Fenster, Reiter und Menü | `src/nemo-window.c`, `src/nemo-window-slot.h`, `src/nemo-window-menus.c`, `gresources/nemo-shell-ui.xml` |
| Ansichten und Filter | `src/nemo-view.c`, `src/nemo-list-view.c`, `src/nemo-icon-view-container.c` |
| Einstellungen, Installationshilfe und Übersetzung | `src/nemo-file-management-properties.c`, `libnemo-private/org.nemo.gschema.xml`, `src/nemo-network-ui.c`, `src/nemo-network-ui.h`, `po/de.po` |
| Build und Tests | `libnemo-private/meson.build`, `src/meson.build`, `test/meson.build`, neu `test/test-nemo-compare.c` |

## Prüfung

Der separate Meson-Build mit den vorhandenen lokalen Entwicklungswerkzeugen
umfasste alle Ziele. Die optionalen Build-Optionen für Video-Vorschau, EXIF
und XMP waren deaktiviert. Die Introspection-Werkzeuge meldeten die bekannte
Warnung zu FileInfo und erzeugten die Typbibliothek.

Alle 31 Tests der sieben Gruppen Compare, Network, Grouping, Typeahead,
Scroll views, Text viewers und Nemo history bestanden. Die zehn neuen
Testfälle lassen sich mit `meson test -C BUILD Compare --print-errorlogs`
ausführen. Die Übertragungstests laufen, wenn rsync verfügbar ist.
Der Berechtigungstest setzt einen unprivilegierten Benutzer voraus.

Geprüft wurden leere und verschachtelte Ordner, 3.000 Dateien, beide
Einwegrichtungen und beidseitige Übertragungen, Datum und Größe,
unterschiedliche Inhalte bei gleicher Größe und Zeit, weitere Leseblöcke,
Ausschlüsse, versteckte und abgewählte Dateien, symbolische Verweise,
Typkonflikte, fehlende Rechte, Sonderzeichen einschließlich Zeilenumbruch,
Unicode, führendes Minuszeichen, Raute und Semikolon. Weitere Tests deckten
eine fehlende rsync-Installation über einen isolierten Suchpfad, den Abbruch
während des Schreibens, einen ausgetauschten Zielordner, geänderte Dateien
und den Löschschutz ab.

Die zusätzlichen GTK-Prüfungen verwendeten Xvfb, eigene Testprofile und
künstliche Dateien. Geprüft wurden Menü und F3-Leiste, alle drei Ansichten,
Filter, Wechsel von Ordnern und Tabs, Vorschau, Konfliktauswahl, abgebrochene
Löschbestätigung, eine tatsächliche lokale Übertragung sowie F7, die
Netzwerkansicht mit simulierten Geräten, Verlauf, Programmauswahl,
Gruppierung, Buchstabenauswahl und Strg+Mausrad. Bei Strg+L trat die schon
vorher beobachtete GTK-Zeichenwarnung auf.

Ein Verbindungsverlust wurde durch den Austausch des Zielverzeichnisses
simuliert. Echte NAS- und USB-Ausfälle, ein volles Laufwerk und eine
Paketinstallation wurden nicht live getestet. Die Testläufe änderten
keine produktiven Dateien und ersetzten die installierte Nemo-Version nicht.
