# Netzwerk in Nemo

**Netzwerk** in der Seitenleiste öffnet weiterhin `network:///`. Die Leiste
über dem Dateibereich zeigt den Suchfortschritt und anschließend die Zahl der
Geräte und der angekündigten oder verbundenen Dateidienste. **F5** und
**Erneut suchen** aktualisieren die Ansicht. **Abbrechen** stoppt die
laufende Suche für alle offenen Netzwerkansichten.

![Netzwerk mit vier simulierten Geräten](screenshots/network.png)

Ein Doppelklick öffnet einen einzelnen Dienst direkt. Bei mehreren Diensten
zeigt Nemo sie im selben Reiter an. **Zurück** führt zur Geräteliste.
Bei SMB bestimmt der Server, welche Freigaben aufgelistet werden dürfen.
Bei FTP und SFTP bestimmt der Server das erreichbare Startverzeichnis.
Über **Mit Server verbinden** lässt sich ein bekanntes Ziel unabhängig von
der automatischen Erkennung öffnen.

Das Kontextmenü kann je nach Auswahl den Namen, eine bekannte IP-Adresse
oder die Netzwerkadressen kopieren, Dienste öffnen und Lesezeichen anlegen.
Bei mehreren Diensten lassen sich alle zusammen oder in der Unteransicht
einzeln speichern. **Gerät aktualisieren** liest die gemeinsame Übersicht
erneut ein. **Verbindung trennen** erscheint am eingebundenen Ziel.
Öffnen, Tabs, Fenster und Eigenschaften verwenden die bisherigen Nemo-Aktionen.

## Einstellungen und Diagnose

Unter **Bearbeiten → Einstellungen → Netzwerk** sind die automatische Erkennung,
Hinweise, IP-Adressen, Dateidienste, Gruppierung und gespeicherte Verbindungen
anfangs aktiviert. Die Geräteliste in der Seitenleiste und die erweiterte
Suche sind zunächst ausgeschaltet. Die Einstellungen gehören zum jeweiligen
Benutzer und liegen unter `org.nemo.preferences` in den Schlüsseln `network-*`.

![Dunkle Ansicht mit der optionalen Geräteliste](screenshots/network-dark.png)

Über das Informationssymbol oder **Netzwerkunterstützung prüfen** in den
Einstellungen zeigt Nemo die einzelnen Funktionen und mögliche Abhilfen.
Die Bilder stammen aus einem isolierten GTK-Test mit simulierten Geräten.

![Diagnose bei fehlendem wsdd und ausgeschalteter klassischer SMB-Anzeige](screenshots/network-diagnostics.png)

Neben **Klassische Windows-Netzwerkanzeige** blendet **Aktivieren** die von
GVfs erkannten SMB-Geräte direkt unter **Netzwerk** ein. **Deaktivieren**
schaltet diese Anzeige wieder aus. Die Schaltfläche erscheint bei verfügbarer
SMB-Unterstützung und einer änderbaren Desktop-Einstellung. Die Auswahl gilt
für alle Programme des eigenen Benutzerkontos, die GVfs verwenden. Sie ändert
den Anzeigemodus zwischen `merged` und `disabled`. SMB1 wird dadurch nicht
aktiviert. Direkte Freigabeadressen funktionieren unabhängig von der Anzeige.

| Befund | Bedeutung |
| --- | --- |
| Keine Geräte gefunden | Die Abfrage ergab keine Geräte. Daraus folgt kein Installationshinweis. |
| Keine Netzwerkverbindung | Der Netzwerkmonitor meldet keine Verbindung. Ein lokales Netz kann trotzdem erreichbar sein. |
| Deaktiviert | Eine Desktop-Einstellung schaltet diese Anzeige aus. Die Prüfung allein ändert sie nicht. |
| Nicht unterstützt | Das passende URI-Schema fehlt in GIO. Der Paketstatus lässt sich daraus allein nicht ableiten. |
| Nicht installiert | Der benötigte Helfer fehlt nach den lokal verfügbaren Hinweisen. |
| Nicht erreichbar oder eingeschränkt | Ein Backend oder Dienst antwortet nicht wie erwartet oder ist noch nicht bereit. |
| Status unbekannt | Die Prüfung war nicht möglich oder es liegt nur ein gespeichertes oder vermutetes Ziel vor. |

Die Hinweisleiste erscheint nur in der Netzwerkübersicht. Schließen blendet
denselben Befund während der Sitzung aus. Eine relevante Änderung kann den
Hinweis wieder einblenden. **Erneut prüfen** umgeht den 60-Sekunden-Cache.

Für fehlendes `wsdd` oder `avahi-daemon` nennt Nemo Zweck und Paket vor der
Bestätigung. Die Paketnamen sind lokal festgelegt. Wenn das System einen
grafischen Handler für `apt:` bereitstellt, kann der Benutzer die Installation
dort fortsetzen. Sonst erscheint eine Anleitung für die Softwareverwaltung.
Nemo selbst ruft keinen Paketmanager mit erhöhten Rechten auf. Der URI-Aufruf
meldet keinen Abschluss zurück. Deshalb prüft Nemo bei Rückkehr zum Fenster
sowie nach 10, 40 und 100 Sekunden erneut und aktualisiert die automatische
Erkennung bei Erfolg. Bei späterem Abschluss hilft **Erneut prüfen**.
Falls die Sitzung neue Backends erst beim nächsten Anmelden erkennt, vorher
offene Arbeiten speichern und einmal ab- und wieder anmelden.

## Befund auf dem untersuchten Rechner

Die lokale Bestandsaufnahme nutzte Paketinformationen, registrierte
GIO-Schemata, GSettings, D-Bus und die Liste vorhandener Einbindungen.
Es wurden keine Netzwerkgeräte kontaktiert, um den Befund zu ermitteln.

| Komponente | Ergebnis und Auswirkung |
| --- | --- |
| GVfs | `gvfs-backends` ist installiert. GIO meldete `network`, `smb`, `wsdd`, `dns-sd`, `ftp`, `ftps`, `ftpis`, `sftp`, `ssh`, `nfs`, `dav` und `davs`. |
| WS-Discovery | Das GVfs-Backend ist vorhanden. `org.gnome.system.wsdd display-mode` steht auf `merged`. Das vom Backend aufgerufene Hilfsprogramm und das Paket `wsdd` fehlen. Dadurch können Windows-Geräte in der automatischen Anzeige fehlen. |
| Klassisches SMB-Browsing | `org.gnome.system.smb display-mode` steht auf `disabled`. Das entspricht hier der Vorgabe. Direkte SMB-Adressen bleiben unterstützt. Nemo aktiviert kein SMB1. |
| Avahi und DNS-SD | `avahi-daemon` ist installiert. `GetState` meldete den laufenden Zustand 2. `org.gnome.system.dns_sd display-local` steht auf `merged`. |
| Verbindung | NetworkManager meldete Zustand 70, GNetworkMonitor eine Verbindung. Zum Prüfzeitpunkt waren keine entfernten GVfs-Einbindungen sichtbar. |
| Softwareverwaltung | Für `apt:` war `captain.desktop` registriert. Es erfolgte keine Übergabe an die Softwareverwaltung. |

## Erweiterte Suche

**Erweiterte Suche** erklärt den Vorgang und verlangt die Auswahl eines
eigenen oder ausdrücklich vertrauenswürdigen Netzes. Erst mit dem zusätzlichen
Häkchen merkt sich Nemo die Verbindung für spätere automatische Suchen.
Unter **Vertrauenswürdige Netzwerke verwalten** lassen sich Einträge entfernen.

- Die optionale Funktion verwendet NetworkManager über den Systembus,
  Linux-Netzwerkschnittstellen und GSocket. Zugelassen sind aktive physische
  WLAN- oder Ethernet-Verbindungen mit privater IPv4-Adresse und Präfix
  /24 bis /30. VPNs und virtuelle Adapter werden übersprungen.
- Für das Wiedererkennen speichert Nemo eine lesbare Bezeichnung mit
  Schnittstelle und Netzbereich sowie einen SHA-256-Wert aus Profil-UUID,
  Schnittstelle, Netz, Präfix und Kennung des Zugangspunkts. Im LAN dient
  die bereits im ARP-Cache bekannte Gateway-MAC als Kennung. Fehlt eine
  Voraussetzung, bleibt das Netz von der erweiterten Suche ausgeschlossen.
  Diese Merkmale sind kein kryptografischer Identitätsnachweis.
- Nemo prüft die erste IPv4-Konfiguration und wählt bei mehreren passenden
  gespeicherten Netzen automatisch höchstens eines. Der Wechsel zu einem
  anderen WLAN-Zugangspunkt kann eine erneute Freigabe erfordern.
- Die Suche überprüft vor dem Start erneut die Netzkennung. Die Sockets
  sind an die lokale Adresse und Schnittstelle gebunden. Netzadresse, eigene
  Adresse und Broadcast werden übersprungen. Maximal 16 TCP-Verbindungen
  laufen gleichzeitig, mit 180 ms je Durchgang und rund 15 Sekunden
  Gesamtbudget für die Portprüfung. Langsame Geräte können fehlen.
- Geprüft werden TCP 445, 22, 21, 990 und 2049. Nemo sendet keine
  Anwendungsdaten oder Anmeldeversuche. Offene Ports liefern ausschließlich
  **mögliche** Dienste. SSH allein bestätigt kein SFTP. HTTP allein wird
  nicht als WebDAV gewertet.
- Beim erneuten Öffnen innerhalb einer Minute verwendet Nemo das Ergebnis
  nach Prüfung der Netzkennung erneut. F5 fordert eine neue Suche an.
  Das Schließen der letzten Übersicht bricht die Suche ab. Änderungen der
  Verbindung verwerfen die Ergebnisse. Die Seitenleiste startet keine Suche.

## Umsetzung und Grenzen

Nemo verwendet weiter seine normale Verzeichnisansicht, Lesezeichen,
Gruppierung, den bestehenden Netzwerkbereich und die GTK-/GVfs-Anmeldung.
Benutzer, Domäne, Gastzugriff, anonymes FTP, Schlüssel und Schlüsselbund
bleiben vom jeweiligen Backend abhängig. Vor einem neuen unverschlüsselten
FTP-Verbindungsaufbau warnt Nemo. Die Erweiterung speichert keine Passwörter
und bestätigt weder SSH-Schlüssel noch TLS-Zertifikate automatisch.

Neu sind die asynchrone Diagnose, eine gemeinsame Geräteübersicht mit
schreibgeschützten Geräteeinträgen, die optionale lokale Suche, die
Gerätespalten, Statusanzeigen und ergänzende Aktionen. Der Serverdialog
bietet auch FTPS mit explizitem und implizitem TLS sowie NFS an, soweit GIO
sie unterstützt. Es gibt keine neue zwingende Bibliothek, keinen eigenen
Dienst und keine Abhängigkeit von externen Scanprogrammen. GVfs-Backends,
Avahi und wsdd werden je nach Funktion benötigt. NetworkManager und die
Linux-spezifischen Schnittstellen sind nur für die erweiterte Suche nötig.

Die Übersicht liest GVfs in einem Arbeits-Thread. Der erste Aufbau zeigt
bereits bekannte Einträge, danach folgen die abgeschlossene Abfrage und
zusammengefasste Änderungen des Verzeichnismonitors. Die Abfrage hat ein
Zeitlimit von zehn Sekunden. Weitere Quellen sind GVolumeMonitor und
Nemo-Lesezeichen. Reine Navigationsordner wie das Windows-Netzwerk bleiben
separat und gehen nicht in den Gerätezähler ein.

Ein gemeinsamer Hostname kann mehrere Dienste verbinden. Reine Anzeigenamen
reichen dafür nicht aus. Bei numerischen Adressen berücksichtigt Nemo die
Bezeichnung oder ein identisches Dienstziel. Es gibt keine dauerhafte
Geräteidentität anhand der IP. Aliase, wechselnde Adressen und getrennte
DNS-SD-Ziele können zu mehreren Einträgen führen. IP-Adressen erscheinen,
wenn sie aus dem Ziel bekannt sind. Es gibt keine zusätzlichen DNS-Abfragen
zur Vervollständigung der Spalten. Typen folgen den gelieferten Symbolen.

**Verfügbar** bedeutet, dass ein Dienst angekündigt wurde. Erst eine
Einbindung ergibt **Verbunden**. Vorübergehend fehlende Ankündigungen
erscheinen als **Zuletzt gesehen**. Ein Verbindungsfehler bei einem einzelnen
Ziel kann **Nicht erreichbar** auslösen. Bei mehreren Diensten bleibt der
Status des Geräts vom Ausfall eines einzelnen Dienstes unberührt.
Gespeicherte Adressen allein belegen keine Erreichbarkeit.

## Prüfung des Entwicklungsstands

Alle drei Stufen wurden separat gebaut und nach jeder Stufe getestet.
Die abschließende Prüfung verwendete den vollständigen getrennten Build mit
lokalen Entwicklungswerkzeugen. Die optionalen Build-Optionen für
Videovorschau, EXIF und XMP waren ausgeschaltet. Das installierte Nemo und
seine Einstellungen blieben unverändert.

| Prüfung | Ergebnis |
| --- | --- |
| Stufe 1 | Zustände bei vollständiger Unterstützung, fehlendem wsdd, fehlendem oder nicht erreichbarem Avahi, ausgeschalteter Anzeige, fehlenden Backends und fehlender Verbindung geprüft. |
| Stufe 2 | Zusammenführung, Namensgleichheit, Bereichsgrenzen, Einzelziel, Diensteliste, Rückkehr und Abbruch geprüft. |
| Stufe 3 | Statuswechsel, Einbindungen im Modell, Kontextmenü, Lesezeichen, Einstellungen, Seitenleiste, helle und dunkle Darstellung geprüft. |
| Gesamter Build | Alle 21 Tests in den sechs Meson-Gruppen Network, Grouping, Typeahead, Scroll views, Nemo history und Text viewers bestanden. |
| Isolierte GTK-Läufe | Leere und nachträglich befüllte Ansicht, mehrere Tabs, F3, Ein- und Ausblenden der Vorschau mit F7, drei Ansichten, F5, ausgeblendete Hinweise, abgebrochene Installationsbestätigung, Verlauf und Filter, Buchstabenauswahl, Strg+Mausrad und Programmauswahl geprüft. |
| Simuliertes WLAN | Im /30-Testnetz gab es vor der Zustimmung keine Portprüfung, danach fünf simulierte Prüfungen am einzigen fremden Host. Zurück nutzte den Cache, F5 wiederholte die Prüfung. Nach Änderung der simulierten BSSID erfolgte keine weitere Prüfung. |
| Leerlauf | In einer fünfsekündigen Stichprobe belegte der Testprozess rund 0,04 CPU-Sekunden. Es gab keine neue Abfrage. Nach Verlassen der Übersicht lösten simulierte Änderungen keine weitere Abfrage aus. |

Die Netzwerk-Modelltests stehen in `test/test-nemo-network.c`. Die
zusätzlichen GTK-Läufe nutzten temporäre Testwerkzeuge, Xvfb, getrennte
Benutzerverzeichnisse, private D-Bus-Sitzungen und simulierte GVfs-Daten.
Bei der WLAN-Simulation ersetzten lokale Socket-Paare die Netzwerkverbindungen.

Echte Serveranmeldungen, Freigaben, Schlüsselbundzugriffe, Zertifikatsdialoge,
Paketinstallationen und aktive Suchen im realen Netz wurden nicht ausgeführt.
Die Tab-Wiederherstellung nach einem Neustart und externe Erweiterungen
wurden nicht einzeln abgenommen. Beim Aufruf der Adresszeile mit Strg+L war
im GTK-Test vereinzelt eine Zeichenwarnung zu sehen. Sie ließ sich bereits
mit der vorherigen Version reproduzieren.
