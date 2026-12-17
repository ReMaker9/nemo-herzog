# Nemo für Linux Mint · Erweiterungen von ReMaker9

[English](README.md) · **Deutsch**

Diese eigenständige Weiterentwicklung von [Linux Mints Dateimanager Nemo](https://github.com/linuxmint/nemo) basiert auf **Nemo 6.8.5** für Cinnamon. Du kannst zum Beispiel mit `Ku` zum Kundenordner springen, zuletzt geöffnete Dateien wiederfinden oder vor einer Sicherung zwei Ordner miteinander vergleichen.

![Zwei Ordner in Nemo mit den Ergebnissen des Vergleichs. Bericht.txt ist links neuer, Kunden.txt liegt nur links und Notizen.txt nur rechts.](docs/screenshots/compare.png)

Mit <kbd>F3</kbd> öffnest du die geteilte Ansicht. Die Spalte **Vergleich** zeigt, wo sich die beiden Ordner unterscheiden.

## Installation unter Linux Mint Cinnamon

Öffne nach der Neuinstallation ein Terminal und führe diese Befehle als normaler Benutzer aus. Falls Git schon installiert ist, kannst du die erste Zeile überspringen.

```sh
sudo apt update && sudo apt install git
git clone https://github.com/ReMaker9/nemo-herzog.git
cd nemo-herzog
./mint-setup
```

**Melde dich ab und wieder an.** Öffne danach **Dateien** im Mint-Menü. Nur die Paketverwaltung braucht sudo. Das Skript baut die ausgecheckte Version, prüft alle acht Testgruppen und aktiviert das Komplettpaket für dein Benutzerkonto. Mints Nemo-Paket und der Cinnamon-Desktop bleiben erhalten. Vorhandene persönliche Starter sichert das Skript unter `~/.local/opt/nemo-herzog/originals`. Geöffnete Fenster bleiben offen.

Für ein **Update** führst du im ausgecheckten Verzeichnis diese Befehle aus.

```sh
git pull --ff-only
./mint-setup nemo
```

Mit `./mint-setup nemo --remove` stellst du die **vorherigen Starter** wieder her. Einstellungen, Verlauf und installierte APT-Pakete bleiben erhalten. Melde dich nach einem Versionswechsel ab und wieder an.

`./mint-setup --list` zeigt alle verfügbaren Programme an. Bisher ist das nur Nemo. Ohne Programmnamen installiert das Skript alle eingetragenen Programme. Wenn die Bauwerkzeuge und Bibliotheken bereits vorhanden sind, kannst du mit `./mint-setup nemo --no-apt` die Paketverwaltung überspringen. Für weitere Programme trägst du den Namen in [mint-setup](mint-setup) ein und ergänzt ein passendes Skript neben [setup/nemo.py](setup/nemo.py).

## Was ist neu?

| Funktion | So probierst du sie aus |
| --- | --- |
| [Schnellauswahl](#schnellauswahl) | `K`, `Ku` oder denselben Namensanfang mehrmals tippen |
| [Ansichten und Zoom](#ansichten-und-zoom) | <kbd>Strg</kbd> halten und am Mausrad drehen |
| [Gruppierung](#gruppierung) | **Ansicht → Gruppieren nach** öffnen |
| [Zuletzt verwendet](#zuletzt-verwendet) | Auf das Uhrensymbol in der Seitenleiste klicken |
| [Installierte Programme](#installierte-programme) | Links **Programme** öffnen und einen Starter doppelt anklicken |
| [Programme und Installationspakete](#programme-und-installationspakete) | Eine EXE, ein Skript oder ein Paket doppelt anklicken |
| [Netzwerk](#netzwerk) | **Netzwerk** in der Seitenleiste öffnen und auf **ⓘ** klicken |
| [Vergleich und Synchronisierung](#vergleich-und-synchronisierung) | <kbd>F3</kbd> drücken und links und rechts je einen Ordner öffnen |

Die aufklappbaren Abschnitte enthalten weitere Bildschirmaufnahmen und die zugehörigen Einstellungen. Alle Aufnahmen stammen aus der deutschsprachigen Anwendung mit Beispieldateien und simulierten Netzwerkgeräten.

## Schnellauswahl

Klicke in den Dateibereich und tippe den Anfang eines Namens. Die übrigen Einträge bleiben sichtbar. Nemo berücksichtigt zuerst Ordner und danach Dateien. Groß- und Kleinschreibung spielen dabei keine Rolle.

| Eingabe | Auswahl im Beispielordner |
| --- | --- |
| `K` | Der erste passende Ordner **Karten** |
| `Ku` | Der Ordner **Kunden** |
| `KuKu` | Der nächste Treffer **Kundenliste.ods** |
| `KuKuKu` | Die Datei **Kundenxy.txt** |

![Nach der Eingabe von Ku ist der Ordner Kunden in der vollständigen Liste markiert.](docs/screenshots/typing-ku.png)

<details>
<summary>Treffer durchgehen und die Eingabezeit ändern</summary>

**Erster Treffer mit K**

![K markiert den Ordner Karten.](docs/screenshots/typing-k.png)

**Nächster Treffer mit erneutem Ku**

![KuKu wechselt die Markierung zur Datei Kundenliste.ods.](docs/screenshots/typing-next.png)

Unter **Bearbeiten → Einstellungen → Verhalten** legst du fest, wie lange Nemo auf den nächsten Tastendruck wartet. Die Vorgabe beträgt **350 ms**, einstellbar von 50 bis 5.000 ms. Deaktivierst du die Auswahl durch Tippen, filtert Nemo die Ansicht bei der Eingabe.

![Verhalten mit der maximalen Pause von 350 ms und 14 Tagen Aufbewahrungsdauer.](docs/screenshots/prefs-behavior.png)

</details>

## Ansichten und Zoom

Unter **Bearbeiten → Einstellungen → Ansichten → Symbole in Nemo** kannst du ein eigenes Symbolthema wählen. Der Wechsel wird sofort in den Nemo-Fenstern sichtbar. Cinnamon und die Symbole auf dem Schreibtisch bleiben unverändert. **Symbolthema des Desktops** übernimmt wieder die Vorgabe von Cinnamon.

Für ein zusätzliches Symbolthema klicke auf **Symbolordner öffnen**. Entpacke das Thema dort in einen eigenen Unterordner, zum Beispiel `MeinThema/index.theme` mit den zugehörigen Symbolen. Schließe die Einstellungen und öffne sie erneut, um das Thema auszuwählen.

Mit **Strg + Mausrad** durchläufst du die Größen der Listenansicht, der Kompaktansicht und der Symbolansicht. In die andere Richtung geht es wieder zurück. Das Mausrad allein scrollt weiter durch den Ordner.

Unter **Bearbeiten → Einstellungen → Ansichten → Ansichten und Größen auswählen …** kannst du bis zu **21 Stufen** kombinieren. Ein Klick auf den Namen einer Ansicht schaltet die ganze Zeile um. Wer nur Liste und Symbole nutzt, kann so die Kompaktansicht überspringen.

![Für jede der drei Ansichten lassen sich sieben Zoomstufen von 33 bis 400 Prozent auswählen.](docs/screenshots/zoom-levels.png)

<details>
<summary>Denselben Ordner in drei Ansichten ansehen</summary>

**Listenansicht** · Größe, Typ und Änderungsdatum stehen nebeneinander.

![Der Ordner Projekte als Liste.](docs/screenshots/wheel-list.png)

**Kompaktansicht** · Die Namen laufen in Spalten von oben nach unten.

![Der Ordner Projekte in der Kompaktansicht.](docs/screenshots/wheel-compact.png)

**Symbolansicht** · Ordner und Dateien erscheinen in einem Raster.

![Der Ordner Projekte in der Symbolansicht.](docs/screenshots/wheel-icons.png)

Der Wechsel ist standardmäßig aktiv. Wenn du ihn abschaltest, zoomt **Strg + Mausrad** innerhalb der aktuellen Ansicht.

![Einstellungen für den Ansichtswechsel mit Strg und Mausrad.](docs/screenshots/prefs-views.png)

</details>

## Gruppierung

Unter **Ansicht → Gruppieren nach** oder per Rechtsklick auf eine freie Fläche wählst du **Änderungsdatum, Erstellungsdatum, Dateityp, Dateigröße, Anfangsbuchstabe** oder **Dateiendung**. Die Sortierung innerhalb einer Gruppe bleibt unabhängig von der Reihenfolge der Gruppen.

![Listenansicht mit getrennten Gruppen für Ordner, Bilder, Dokumente, Tabellen und PDF-Dateien.](docs/screenshots/groups-type.png)

<details>
<summary>Gruppen einklappen, per Tastatur bedienen und je Ordner speichern</summary>

Ein Klick auf die Überschrift klappt eine Gruppe ein oder aus. Mit **Strg + Umschalt + ↑/↓** wechselst du zur nächsten Überschrift. **Eingabe** oder die **Leertaste** klappt sie um. **Strg + A** erfasst nur sichtbare Einträge.

![Alle Gruppen sind eingeklappt. Die Anzahl der Einträge bleibt sichtbar.](docs/screenshots/groups-collapsed.png)

**Nach Änderungsdatum** findest du die heute bearbeiteten Dateien auf einen Blick.

![Dateien in Gruppen nach ihrem Änderungsdatum.](docs/screenshots/groups-date.png)

Auch die **Symbolansicht** und die **Kompaktansicht** unterstützen Gruppen.

![Dateitypgruppen mit großen Symbolen.](docs/screenshots/groups-icons.png)

![Kompakte Dateigruppen in Spalten.](docs/screenshots/groups-compact.png)

Unter **Bearbeiten → Einstellungen → Ansichten → Gruppierung** wählst du die Vorgabe für neue Ordner. Dort kannst du die Anzahl der Einträge einblenden und die Gruppierung sowie den Aufklappzustand je Ordner speichern.

![Einstellungen für Standardgruppierung, Objektanzahl und gespeicherte Gruppen.](docs/screenshots/prefs-groups.png)

[Weitere Hinweise zur Gruppierung](docs/file-grouping.md)

</details>

## Zuletzt verwendet

Die Symbolansicht zeigt Vorschaubilder für lokale Dateien wie PNG und PDF. Dafür gelten die Vorschauoptionen der Originaldateien. Die Reihenfolge richtet sich weiterhin nach dem gewählten Sortierkriterium.

Unter **Bearbeiten → Einstellungen → Verhalten** kannst du **Beim Start „Zuletzt verwendet“ öffnen** aktivieren. Dann zeigt Nemo beim Start ohne Ziel deinen persönlichen Verlauf. Die Wiederherstellung der Reiter pausiert, solange diese Option aktiv ist. Direkt geöffnete Ordner und die Menüaktion **Persönlicher Ordner** behalten ihr Ziel.

Das Uhrensymbol links öffnet den Verlauf direkt im Dateibereich. Beim Sortieren nach **Zuletzt geöffnet** stehen die neuesten Einträge oben, unabhängig davon, ob es Dateien oder Ordner sind. Die Spalte **Speicherort** hilft bei gleichnamigen Dateien. Nemo merkt sich die Ansicht, die ausgewählten Spalten und auf Wunsch die Gruppierung.

![Nemo-Verlauf mit gleichnamigen Angeboten aus zwei Ordnern, Zeitstempeln und Dateigrößen.](docs/screenshots/recent-alle.png)

**Alle**, **Ordner** und **Dateien** verwenden den persönlichen Nemo-Verlauf. **Systemweit** zeigt den gemeinsamen Desktop-Verlauf der Anwendungen desselben Benutzerkontos, sofern der Dienst verfügbar ist. Jeder Reiter und jede Fensterhälfte behält den eigenen Filter.

<details>
<summary>Alle Filter, gruppierte Liste und Datenschutz</summary>

**Ordner** zeigt die besuchten Verzeichnisse.

![Nur die zuletzt besuchten Ordner.](docs/screenshots/recent-ordner.png)

**Dateien** zeigt die in Nemo geöffneten Dateien.

![Nur die zuletzt geöffneten Dateien.](docs/screenshots/recent-dateien.png)

**Systemweit** bezieht auch Einträge anderer Anwendungen ein.

![Gemeinsamer Desktop-Verlauf des angemeldeten Benutzers im dunklen Design.](docs/screenshots/recent-systemweit.png)

**Gruppierte Liste** · Auch nach einem Ordnerwechsel kannst du mit der gewählten Darstellung weiterarbeiten.

![Zuletzt verwendet mit aufgeklappten Datumsgruppen.](docs/screenshots/recent-grouped.png)

Unter **Bearbeiten → Einstellungen → Verhalten** bestimmst du die Aufbewahrungsdauer des Nemo-Verlaufs. Die Vorgabe beträgt **14 Tage**, einstellbar von 1 bis 365 Tagen. Nemo berücksichtigt die Datenschutzeinstellung des Desktops.

Mit **Speicherort öffnen** gelangst du zum Original. **Aus Verlauf entfernen** und **Entf** entfernen den Verweis. Die Datei oder der Ordner bleibt erhalten.

![Kontextmenü mit Speicherort öffnen und Aus Verlauf entfernen.](docs/screenshots/recent-menu.png)

**Angezeigten Verlauf leeren** betrifft den gewählten Filter. Prüfe die Rückfrage besonders bei **Systemweit**, da andere Anwendungen denselben Verlauf verwenden.

![Nemo fragt vor dem Leeren des eigenen Verlaufs nach.](docs/screenshots/recent-clear.png)

[Details zu Filtern, Speicherung und Datenschutz](docs/recent-filters.md)

</details>

## Installierte Programme

**Programme** in der Seitenleiste zeigt die sichtbaren Menüeinträge deiner Sitzung mit ihren Symbolen. Ein Doppelklick startet das ausgewählte Programm. Steam bleibt als Anwendung sichtbar, einzelne Steam-Spielverknüpfungen werden ausgeblendet. Unter **Bearbeiten → Einstellungen → Ansichten → „Programme“ in der Seitenleiste anzeigen** kannst du den Eintrag ausblenden.

Nemo gruppiert die Starter zunächst nach **Programmkategorie**. **Systemprogramme** umfasst die Menüeinträge für Systemwerkzeuge und Einstellungen, darunter die Werkzeuge von Mint und Cinnamon. Über **Ansicht → Gruppieren nach** kannst du beispielsweise zum Anfangsbuchstaben wechseln. Die optionalen Größen- und Datumsspalten beziehen sich auf die Menüdatei.

**Rechtsklick → Eigenschaften** oder **Alt + Eingabe** zeigt den Pfad zum Menüeintrag, die ausführbare Datei und den Startbefehl. Nemo erkennt Flatpak, Snap und AppImage anhand der Starter und fragt bei Debian-Paketen den Paketnamen über `dpkg-query` ab. Ob ein Debian-Paket über die Anwendungsverwaltung, APT oder eine lokale Datei installiert wurde, lässt sich daraus nicht ableiten. Fehlt ein Nachweis, erscheint **Unbekannt**.

## Programme und Installationspakete

Ein Doppelklick auf eine lokale **EXE-Datei** öffnet eine Auswahl passender Programme. Nemo bietet installiertes Wine auch dann an, wenn es im Desktop-Menü für EXE-Dateien fehlt. Weitere Programme erscheinen abhängig von den Dateizuordnungen des Systems. Über **Anderes Programm auswählen …** erreichst du die vollständige Programmauswahl.

![Windows-Programm mit Wine starten, als Archiv öffnen oder eine andere Anwendung auswählen.](docs/screenshots/open-windows.png)

**Starte nur Programme und Installationspakete aus Quellen, denen du vertraust.** Ein angebotenes Programm garantiert noch keine Kompatibilität mit der ausgewählten Datei.

<details>
<summary>Windows-Installer, Linux-Pakete, AppImages und Linux-Programme</summary>

**Windows-Installer (.msi)** · Mit installiertem Wine kannst du die Installation anstoßen.

![Der MSI-Dialog bietet Mit Wine installieren an.](docs/screenshots/open-msi.png)

**Debian-Pakete (.deb)** · Öffne das Paket im Paketinstallationsprogramm, um es vor der Installation zu prüfen. Für RPM-, Flatpak- und Flatpakref-Dateien hängt die Auswahl ebenfalls von den installierten Anwendungen ab.

![DEB-Datei mit dem Paketinstallationsprogramm oder der Archivverwaltung öffnen.](docs/screenshots/open-deb.png)

**AppImage** · Bei fehlendem Ausführungsrecht kannst du die Datei über **Ausführbar machen und starten** freigeben, sofern du die Berechtigung ändern darfst. Nemo ergänzt das Ausführungsrecht nur für den Eigentümer.

![AppImage mit der Aktion Ausführbar machen und starten.](docs/screenshots/open-appimage.png)

**Linux-Programm** · Für ausführbare Programme stehen der direkte Start und der Start im Terminal zur Wahl.

![Linux-Programm direkt oder im Terminal starten.](docs/screenshots/open-linux.png)

</details>

<details>
<summary>Shell-Skripte und PHP-Dateien öffnen oder dauerhaft einem Editor zuordnen</summary>

**Shell-Skript ohne Ausführungsrecht** · Du kannst den Inhalt zuerst mit einem Editor prüfen. Die Berechtigung ändert sich erst mit einem Klick auf **Ausführbar machen und starten**.

![Eine SH-Datei anzeigen oder ausdrücklich ausführbar machen.](docs/screenshots/open-script.png)

**Ausführbares Shell-Skript** · Wähle **Im Terminal ausführen**, wenn du die Textausgabe sehen möchtest.

![Ausführbares Skript mit Editor, Terminal und direktem Start.](docs/screenshots/open-terminal.png)

**Ausführbare Textdateien** · Im Modus **Jedes Mal nachfragen** wählst du beispielsweise für PHP einen Editor. Setze **Dateien dieses Typs immer so öffnen** und klicke auf **Datei mit … öffnen**. Das Häkchen merkt sich den Editor. Es gibt keine automatische Erlaubnis zum Ausführen.

![PHP-Datei mit gewählter Textbearbeitung und aktivierter dauerhafter Zuordnung.](docs/screenshots/open-php.png)

Unter **Bearbeiten → Einstellungen → Verhalten → Ausführbare Textdateien** kannst du jede Zuordnung ändern, einzeln zurücksetzen oder alle gespeicherten Zuordnungen entfernen.

![Zwei gespeicherte Editorzuordnungen mit Ändern und Zurücksetzen.](docs/screenshots/prefs-viewers.png)

</details>

## Netzwerk

**Netzwerk** zeigt erkannte Geräte und ihre Dateidienste. Ein Doppelklick öffnet einen einzelnen Dienst direkt. Bietet ein Gerät mehrere Dienste an, zeigt Nemo sie im selben Reiter. Mit **F5** aktualisierst du die Liste.

![Netzwerk mit vier simulierten Geräten, sechs Dateidiensten und dem Informationssymbol rechts oben.](docs/screenshots/network.png)

**Klassische Windows-Netzwerkanzeige einschalten** · Klicke oben rechts auf **ⓘ** und dann in der Zeile **Klassische Windows-Netzwerkanzeige** auf **Aktivieren**. Die Einstellung gilt für die GVfs-Anwendungen deines Benutzerkontos. SMB1 wird dadurch nicht aktiviert.

<details>
<summary>Gerätedienste, Seitenleiste und dunkle Ansicht</summary>

**Ein Gerät mit mehreren Diensten**

![Die simulierte DiskStation bietet FTP, SFTP und SMB an.](docs/screenshots/network-services.png)

**Geräte in der Seitenleiste** · Unter **Bearbeiten → Einstellungen → Netzwerk** kannst du sie einblenden.

![Netzwerkübersicht mit zusätzlich eingeblendeten Geräten links.](docs/screenshots/network-sidebar.png)

![Netzwerk mit Seitenleiste im dunklen Design.](docs/screenshots/network-dark.png)

</details>

<details>
<summary>Diagnose, SMB-Schaltfläche, Installationshilfe und erweiterte Suche</summary>

Die **Netzwerkunterstützung** prüft unter anderem Windows-Freigaben, Geräteerkennung und lokale Dienste. Die SMB-Schaltfläche erscheint, wenn das System SMB unterstützt und die Einstellung geändert werden darf.

![Netzwerkdiagnose mit deaktivierter klassischer Windows-Anzeige und der Schaltfläche Aktivieren.](docs/screenshots/network-diagnostics.png)

Nach dem Einschalten kannst du die Anzeige an derselben Stelle wieder deaktivieren. Die Windows-Geräteerkennung über WS-Discovery hat einen eigenen Status.

![Aktivierte klassische Windows-Netzwerkanzeige mit Deaktivieren.](docs/screenshots/network-enabled.png)

Bei erkannten fehlenden Komponenten wie **wsdd** oder **Avahi** bietet Nemo eine Installationshilfe an. Vor der Übergabe an die Softwareverwaltung fragt Nemo nach.

![Rückfrage zur Installation der fehlenden Systemkomponente wsdd.](docs/screenshots/network-install.png)

Die **Erweiterte Suche** prüft mögliche Dateidienste in einem ausgewählten lokalen Netzwerk. Verwende sie nur in Netzen, die du durchsuchen darfst. Eine automatische Wiederholung erfordert die ausdrückliche Freigabe als vertrauenswürdiges Netzwerk.

![Erweiterte Suche mit ausgewähltem Testnetz und nicht gesetztem Vertrauenshäkchen.](docs/screenshots/network-search.png)

**Bearbeiten → Einstellungen → Netzwerk** verwaltet die Erkennung, Hinweise, angezeigte Spalten, gespeicherte Verbindungen und vertrauenswürdige Netzwerke.

![Netzwerkeinstellungen mit Schaltflächen für vertrauenswürdige Netzwerke und die Diagnose.](docs/screenshots/network-prefs.png)

[Netzwerkdienste, Diagnose und Grenzen der Erkennung](docs/network.md)

</details>

## Vergleich und Synchronisierung

1. Drücke **F3** und öffne in jeder Fensterhälfte einen Ordner.
2. Klicke auf **Verzeichnisse vergleichen**. Ein Klick auf die Zusammenfassung öffnet die Detailansicht.
3. Wähle **Verzeichnisse synchronisieren …**, lege die Richtung fest und klicke auf **Änderungen anzeigen**.
4. Prüfe die vorgeschlagenen Aktionen. Erst **Auswahl synchronisieren** startet die Übertragung.

![Vorschau mit zwei ausgewählten Übertragungen. Unveränderte Dateien und die nur rechts vorhandenen Notizen werden übersprungen.](docs/screenshots/sync-preview.png)

Im Beispiel wird `Bericht.txt` rechts aktualisiert und `Kunden.txt` nach rechts kopiert. Die nur rechts vorhandene Datei `Notizen.txt` bleibt erhalten. Für den Vergleich genügt GIO. Zum Übertragen benötigt Nemo **rsync** und lokal erreichbare Dateisystempfade.

<details>
<summary>Vergleichsdetails, Übertragungsrichtung, Konflikte und Löschschutz</summary>

**Schnellvergleich oder exakte Prüfung** · Gleiche Größe und Änderungszeit ergeben zunächst **Vermutlich identisch**. Mit **Dateiinhalte exakt vergleichen** prüft Nemo die Inhalte.

![Detailansicht mit relativen Dateinamen, Größe, Datum und Vergleichsergebnis.](docs/screenshots/compare-details.png)

**Richtung wählen** · Du kannst von links nach rechts, von rechts nach links oder in beide Richtungen synchronisieren. Für Ausschlüsse lassen sich Muster wie `*.tmp` und `.git/` angeben.

![Optionen für den Abgleich von links nach rechts.](docs/screenshots/sync-options.png)

**Konflikte lösen** · Übernimm eine Seite, überspringe den Eintrag oder wähle **Beide behalten**. Bei zwei unterschiedlichen Dateiversionen entstehen dann zusätzliche Kopien mit den Endungen `.left` und `.right`.

![Vorschau mit einem offenen Konflikt und den verfügbaren Entscheidungen.](docs/screenshots/sync-conflict.png)

**Löschen ist standardmäßig ausgeschaltet.** Es steht nur beim Abgleich in eine Richtung zur Verfügung. Ausgewählte Löschungen sind dauerhaft und erfordern eine zusätzliche Bestätigung.

![Zusätzliche Rückfrage vor dem endgültigen Löschen einer Zieldatei.](docs/screenshots/sync-confirm.png)

Nach der Übertragung nennt Nemo die Zahl der abgeschlossenen Vorgänge.

![Ergebnis der Synchronisierung mit zwei abgeschlossenen Vorgängen.](docs/screenshots/sync-result.png)

Unter **Bearbeiten → Einstellungen → Vergleich** legst du die Vorgaben für Unterordner, Dateiinhalte, versteckte Dateien, Markierungen und Ausschlussmuster fest.

![Vorgaben für den Verzeichnisvergleich.](docs/screenshots/prefs-compare.png)

[Ausführliche Anleitung zum Vergleichen und Synchronisieren](docs/compare-folders.md)

</details>

## Projekt und Tests

Diese Ausgabe wird unabhängig von Linux Mint entwickelt. Die Änderungen umfassen den Dateimanager, die Einstellungen, deutsche Übersetzungen und automatisierte Tests. Die Bildschirmaufnahmen zeigen die installierte Version unter Linux Mint 22.3 mit Cinnamon. Welche Anwendungen und Netzwerkdienste verfügbar sind, hängt vom jeweiligen System ab.

Das Komplettpaket enthält **39 Tests in zehn Testgruppen**. Einige Tests benötigen eine grafische Sitzung. In einem eingerichteten Meson-Build lassen sich diese Tests so wiederholen.

```sh
meson test -C build --print-errorlogs \
  Typeahead "Scroll views" Grouping "Nemo history" \
  "Text viewers" Programs Applications Network Compare Canvas
```

Mit `test/test-icon-reload.sh build` kannst du zusätzlich das Umbenennen bei vielen gleichzeitigen Dateiänderungen und die Rechteckauswahl beim Einfügen neuer Symbole testen. Der Test verwendet ein temporäres Profil und einen eigenen Bildschirm. Dafür werden Xvfb, xauth, xdotool und dbus-run-session benötigt.

Die ursprünglichen Lizenzbedingungen gelten weiter. Siehe [COPYING](COPYING), [COPYING.LIB](COPYING.LIB), [COPYING.EXTENSIONS](COPYING.EXTENSIONS) und [COPYING-DOCS](COPYING-DOCS).

<details>
<summary>Original README · Linux Mint Nemo (English)</summary>

![Linux Mint upstream build](https://github.com/linuxmint/nemo/actions/workflows/build.yml/badge.svg)

### Nemo
Nemo is a free and open-source software and official file manager of the Cinnamon desktop environment.
It is a fork of GNOME Files (formerly named Nautilus).

Nemo also manages the Cinnamon desktop.
Since Cinnamon 6.0 (Mint 21.3), users can enhance their own Nemo with Spices named Actions.


### History
Nemo started as a fork of the GNOME file manager Nautilus v3.4. Version 1.0.0 was released in July 2012 along with version 1.6 of Cinnamon,
reaching version 1.1.2 in November 2012.

Developer Gwendal Le Bihan named the project "nemo" after Jules Verne's famous character Captain Nemo, who is the captain of the Nautilus.

### Features
Nemo v1.0.0 had the following features as described by the developers:
1. Ability to SSH into remote servers
2. Native support for FTP (File Transfer Protocol) and MTP (Media Transfer Protocol)
3. All the features Nautilus 3.4 had and which are missing in Nautilus 3.6 (all desktop icons, compact view, etc.)
4. Open in terminal (integral part of Nemo)
5. Open as root (integral part of Nemo)
6. Uses GVfs and GIO
7. File operations progress information (when copying or moving files, one can see the percentage and information about the operation on the window title and so also in the window list)
8. Proper GTK bookmarks management
9. Full navigation options (back, forward, up, refresh)
10. Ability to toggle between the path entry and the path breadcrumb widgets
11. Many more configuration options

</details>
