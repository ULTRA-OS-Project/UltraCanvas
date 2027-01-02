# Datenschutzerklärung — UltraTexter

**Version 0.1 (Entwurf zur rechtlichen Prüfung) · 2. Januar 2027**

Diese Erklärung beschreibt, welche personenbezogenen Daten die Anwendung
**UltraTexter** (der Text- und Markdown-Editor, dessen Programm Texter heißt)
verarbeitet, wo diese Verarbeitung stattfindet, welche Dritten sie zu welchem
Zweck kontaktiert und welche Rechte Sie nach der Datenschutz-Grundverordnung
(DSGVO) haben. Sie wird unter [https://ultraos.eu/ultratexter-privacy/]
veröffentlicht und gilt für UltraTexter unter Linux, Windows, macOS und
ULTRA OS, gleich ob es einzeln installiert ist (etwa aus dem Microsoft Store)
oder als Teil der UltraCanvas-Anwendungen. Sie gilt nicht für die Website
selbst, für andere ULTRA-OS-Anwendungen oder für Online-Dienste von ULTRA OS
wie den UltraStore, das ULTRA-OS-Konto und die ULTRA OS Cloud.

> **Prüfstatus.** Dieser Text wurde aus dem Quellcode und der Dokumentation
> von UltraTexter 1.111 erstellt. Offen: die Adresse seiner Seite auf
> ultraos.eu, oben in eckigen Klammern. Er ist noch nicht anwaltlich geprüft.
> In der Prüfung zu bestätigen: dass kein Datenschutzbeauftragter zu benennen
> ist (§ 38 BDSG; andernfalls nennt Abschnitt 1 die Kontaktdaten).

## 1. Verantwortlicher

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Deutschland

E-Mail: [info@ultraos.eu](mailto:info@ultraos.eu)

## 2. Das Wichtigste in Kürze

- UltraTexter ist ein Editor, der **auf Ihrem eigenen Rechner** läuft. Die
  Dokumente, die Sie schreiben, bleiben dort, wo Sie sie speichern;
  UltraTexter sendet sie nirgendwohin.
- UltraTexter **braucht keinen Server** und arbeitet ohne Netzwerkverbindung.
- UltraTexter hat **kein Benutzerkonto bei uns**, sendet uns **keine
  Nutzungsstatistiken, Absturzberichte oder Telemetrie**, enthält **keine
  Werbung** und führt **keine Update-Prüfung** durch, die unsere Server
  kontaktieren würde. Die ULTRA OS Development GmbH erhält, speichert oder
  sieht nicht, was Sie schreiben.
- Zwei Funktionen können das Netzwerk nutzen, und nur, wenn Sie sie
  verwenden: **Auswahl übersetzen** (ein Sprachmodell, das auf Ihrem Rechner
  läuft und einmal heruntergeladen werden muss, oder ein Server oder
  Online-Dienst, wenn Ihr Rechner dafür eingerichtet wurde) und das
  **Drucken** (die Drucker in Ihrem lokalen Netzwerk). Abschnitt 5 beschreibt
  sie.
- UltraTexter ist quelloffene Software. Jeder kann diese Aussagen am Quellcode
  nachprüfen.

## 3. Was UltraTexter auf Ihrem Gerät speichert

UltraTexter legt seine eigenen Dateien in zwei Ordnern Ihres Benutzerkontos
ab:

- im **Einstellungsordner**: `~/.config/UltraTexter/` unter Linux (bzw.
  `$XDG_CONFIG_HOME/UltraTexter/`),
  `~/Library/Application Support/UltraTexter/` unter macOS und
  `%APPDATA%\UltraTexter\` unter Windows;
- im **Datenordner**: `~/.local/share/UltraTexter/` unter Linux (bzw.
  `$XDG_DATA_HOME/UltraTexter/`) und dieselben Ordner wie oben unter macOS und
  Windows.

| Daten | Was es ist | Wo |
|---|---|---|
| Ihre Dokumente | Die Dateien, die Sie öffnen und speichern. UltraTexter liest und schreibt sie an ihrem Ort und behält keine eigene Kopie, abgesehen von den Sicherungskopien unten | wo immer Sie sie speichern |
| Einstellungen | Ihre Festlegungen: Schriften, Design, Symbolleisten, Sprache der Rechtschreibprüfung, automatisches Speichern und Ähnliches | `config.ini` im Einstellungsordner |
| Zuletzt verwendete Dateien | Die Pfade der zuletzt geöffneten Dateien und Ordner, für das Menü *Zuletzt verwendete Dateien*. *Zuletzt verwendete Dateien leeren* löscht die Liste | `recent_files.txt` im Einstellungsordner |
| Suchverlauf | Die Texte, nach denen Sie zuletzt gesucht und durch die Sie ersetzt haben | `search_history.txt` im Einstellungsordner |
| Sicherungskopien (Autosave) | Solange ein Dokument ungespeicherte Änderungen hat, eine Kopie davon, jede Minute geschrieben, damit Ihre Arbeit einen Absturz übersteht. Die Kopie wird gelöscht, wenn Sie das Dokument speichern oder schließen; eine nach einem Absturz zurückgebliebene wird beim nächsten Start zur Wiederherstellung angeboten | `Autosave/` im Datenordner |
| Ihr Wörterbuch und Ihre Ersetzungsliste | Die Wörter, die Sie dem Rechtschreibwörterbuch hinzufügen, und die Ersetzungen, die Sie für *Rechtschreibung bei der Eingabe korrigieren* festlegen. Alle UltraCanvas-Anwendungen auf Ihrem Rechner teilen sie | `UserDictionary.txt`, `ReplacementList.txt` im Ordner `UltraCanvas` neben dem Datenordner |
| Ein Sprachmodell | Nur wenn Sie eines für *Auswahl übersetzen* installieren (siehe 5.1): die Dateien des Modells und das Programm, das es ausführt, gemeinsam mit den anderen ULTRA-OS-Anwendungen, die eines verwenden | der Ordner der lokalen KI-Laufzeit |
| Absturzabbild (nur Windows) | Stürzt UltraTexter ab: das Speicherabbild des Programms in diesem Moment, das Windows zur Diagnose schreibt. Es kann Teile der gerade geöffneten Dokumente enthalten. Es bleibt auf Ihrem Gerät, solange Sie es nicht selbst weitergeben | `%LOCALAPPDATA%\UltraCanvas\CrashDumps\` |

### 3.1 Wie sensible Daten geschützt sind

UltraTexter bewahrt keine Passwörter, Schlüssel oder Kontodaten auf. Seine
Dateien sind gewöhnliche Dateien Ihres Benutzerkontos und so geschützt wie
Ihre anderen Dateien: durch die Anmeldung Ihres Betriebssystems und, wo Sie
sie nutzen, durch die Verschlüsselung Ihres Datenträgers. UltraTexter
verschlüsselt weder Ihre Dokumente noch seine Sicherungskopien.

### 3.2 Wer diese Daten lesen kann

Nur Sie und jeder, der Zugriff auf Ihr Benutzerkonto auf dem Rechner oder auf
dessen Sicherungen hat. UltraTexter lädt diese Ordner nirgendwohin hoch,
synchronisiert oder kopiert sie nicht. Das Löschen der beiden Ordner entfernt
alles, was UltraTexter aufbewahrt; Ihre Dokumente liegen nicht darin und
bleiben erhalten.

### 3.3 Unsere Rolle

Da diese Verarbeitung auf Ihrem Gerät, unter Ihrer Kontrolle und zu Ihren
eigenen Zwecken stattfindet, ist die ULTRA OS Development GmbH für diese
Daten **nicht Verantwortlicher** im Sinne von Art. 4 Nr. 7 DSGVO. Wir
beschreiben sie hier der Transparenz halber und weil die Plattformen und
Stores, über die UltraTexter verbreitet wird, eine Datenschutzerklärung
verlangen.

## 4. Daten, die UltraTexter für seine Aufgabe an einen Server sendet

Keine. Bearbeiten, Suchen, Rechtschreibprüfung, die Markdown-Ansicht, das
automatische Speichern und das Speichern geschehen auf Ihrem Rechner. Es gibt
keinen Server, den UltraTexter erreichen muss, und keine Daten, die es von
selbst sendet.

## 5. Server, die UltraTexter kontaktieren kann, und warum

### 5.1 Auswahl übersetzen

*Bearbeiten → Auswahl übersetzen* übersetzt den markierten Text mit einem
Sprachmodell. Wohin der Text geht, hängt davon ab, was übersetzt:

- **Ein Modell auf Ihrem Rechner (die Voreinstellung).** Die Übersetzung läuft
  auf Ihrem Gerät, und der Text verlässt es nicht. Ist noch kein Modell
  installiert, fragt UltraTexter, ob eines heruntergeladen werden soll.
  Stimmen Sie zu, werden die Dateien des Modells und das Programm, das sie
  ausführt, einmal heruntergeladen, von den Diensten, die sie bereitstellen:
  vor allem Hugging Face (Hugging Face, Inc., USA) für die Modelle und GitHub
  (GitHub, Inc., USA) für das Programm. Diese Dienste erhalten Ihre
  IP-Adresse und den Namen der angeforderten Datei, wie bei jedem Download,
  nicht aber den Text, den Sie übersetzen.
- **Ein Modellserver oder ein Online-KI-Dienst, nur wenn Ihr Rechner dafür
  eingerichtet wurde.** Betreiben Sie einen eigenen Modellserver (auf diesem
  oder einem anderen Ihrer Rechner), kann die Übersetzung dort laufen. Ein
  Online-KI-Dienst wird nur verwendet, wenn die Konfiguration des Systems ihn
  als Übersetzer nennt - eine Einstellung, die Sie oder der Verwalter Ihres
  Rechners vorgenommen haben. In beiden Fällen werden der markierte Text und
  die Zielsprache an diesen Server gesendet; ein Online-Anbieter verarbeitet
  sie nach seiner eigenen Datenschutzerklärung. Von selbst wendet sich
  UltraTexter nie an einen Online-Dienst.

**Übermittelte Daten:** beim Download Ihre IP-Adresse und die angeforderte
Datei; bei einem Modellserver oder Online-Dienst der markierte Text.
**Empfänger:** die oben genannten Bereitstellungsdienste; oder der
eingerichtete Server oder KI-Anbieter, der Anbieter als eigener
Verantwortlicher. **Rechtsgrundlage:** Ihre Einwilligung, erteilt, wenn Sie
dem Download zustimmen oder den Dienst einrichten (Art. 6 Abs. 1 lit. a
DSGVO). **Einstellung:** Lehnen Sie den Download ab oder verwenden Sie die
Funktion nicht; dann wird nichts gesendet.

### 5.2 Drucken

Beim Drucken sucht der Druckdialog nach Druckern in Ihrem lokalen Netzwerk
und sendet das Dokument an den Drucker, den Sie wählen. Das bleibt in Ihrem
Netzwerk; nichts geht an uns oder ins Internet.

### 5.3 Links, die Website und Feedback

Ein Link in einem Dokument öffnet sich in Ihrem Webbrowser, ebenso
*Info → Feedback* und der Link zu unserer Website im Fenster
*Über UltraTexter*. Ab dann gelten die Datenschutzerklärungen des Browsers
und der Website. Die Feedback-Adresse teilt unserer Website mit, dass das
Feedback UltraTexter betrifft, und nichts über Sie oder Ihre Dokumente.

Ein Bild, auf das ein Markdown-Dokument mit einer Webadresse verweist, wird
**nicht geladen**: UltraTexter zeigt an seiner Stelle die Adresse. Bilder,
die auf Ihrem Rechner liegen, werden angezeigt.

### 5.4 Problem melden

*Info → Problem melden* startet die Anwendung UltraFeedback, wo sie
installiert ist, und übergibt ihr zwei Angaben: dass die Meldung UltraTexter
betrifft, und dessen Version. Gesendet wird nichts, bevor Sie die Meldung in
UltraFeedback absenden; dafür gilt dessen eigene Datenschutzerklärung.

### 5.5 Rechtschreibprüfung

Die Rechtschreibprüfung und *Rechtschreibung bei der Eingabe korrigieren*
verwenden die auf Ihrem Rechner installierten Wörterbücher (Hunspell oder die
Rechtschreibprüfung des Systems) sowie Ihr eigenes Wörterbuch und Ihre
Ersetzungsliste (Abschnitt 3). Nichts, was Sie tippen, wird irgendwohin
gesendet.

### 5.6 App-Stores (Installation und Updates)

Wenn Sie UltraTexter aus einem App-Store installieren (etwa dem Microsoft
Store), wickelt der Betreiber des Stores den Download, die Updates und eine
etwaige Zahlung nach seiner eigenen Datenschutzerklärung ab. Der Betreiber
kann außerdem Diagnosedaten zu den von ihm ausgelieferten Anwendungen
erheben, etwa Absturzberichte, entsprechend den Diagnoseeinstellungen Ihres
Betriebssystems. Vom Store erhalten wir die Statistiken, die er jedem
Herausgeber bereitstellt (zum Beispiel Zahlen der Downloads und der Fehler);
identifizieren können wir Sie daraus nicht.

Unser eigener UltraStore und die Downloads auf ultraos.eu sind Dienste von
uns. Wenn Sie UltraTexter dort abrufen, erhalten deren Webserver die
Verbindungsdaten, die jede Website erhält (Ihre IP-Adresse, die Zeit, die
Datei). Das geschieht im Store oder in Ihrem Browser; UltraTexter selbst
kontaktiert sie nicht.

## 6. Was wir nicht tun

UltraTexter

- legt kein Benutzerkonto bei der ULTRA OS Development GmbH an und verlangt
  keines;
- sendet keine Nutzungsstatistiken, Analysen, Absturzberichte oder
  Diagnosedaten an uns oder andere;
- prüft nicht auf Updates, indem es unsere Server kontaktiert;
- zeigt keine Werbung und enthält keine Werbe- oder Tracking-SDKs Dritter;
- sendet weder Ihre Dokumente noch etwas, das Sie tippen, an uns;
- verkauft Ihre Daten nicht und legt sie niemandem offen, abgesehen von den
  Verbindungen, die Abschnitt 5 beschreibt.

Über UltraTexter kommen keine Daten bei uns an: Wir speichern keine
personenbezogenen Daten über seine Nutzer und können Sie anhand Ihrer Nutzung
der Anwendung nicht identifizieren.

## 7. Ihre Rechte

Nach der DSGVO haben Sie das Recht auf Auskunft (Art. 15), Berichtigung
(Art. 16), Löschung (Art. 17), Einschränkung der Verarbeitung (Art. 18),
Datenübertragbarkeit (Art. 20) und Widerspruch (Art. 21), das Recht, eine
Einwilligung jederzeit für die Zukunft zu widerrufen (Art. 7 Abs. 3), sowie
das Recht auf Beschwerde bei einer Aufsichtsbehörde (Art. 77). Die für uns
zuständige Behörde ist die Landesbeauftragte für Datenschutz und
Informationsfreiheit Nordrhein-Westfalen, Kavalleriestraße 2–4,
40213 Düsseldorf.

Da UltraTexter Ihre Daten auf Ihrem eigenen Gerät speichert, üben Sie diese
Rechte unmittelbar auf Ihrem Rechner aus: Ihre Dokumente und die Dateien aus
Abschnitt 3 können Sie selbst lesen, ändern und löschen. Für Daten, die
Hugging Face, GitHub, ein eingerichteter KI-Anbieter oder der Betreiber eines
App-Stores halten, wenden Sie sich bitte an diese; sie sind für diese
Verarbeitung die Verantwortlichen.

Bei Fragen zu dieser Erklärung schreiben Sie an
[info@ultraos.eu](mailto:info@ultraos.eu).

## 8. Kinder

UltraTexter ist ein allgemeiner Editor und richtet sich nicht an Kinder. Es
erhebt für uns keine Daten über seine Nutzer, und eine Altersprüfung findet
nicht statt.

## 9. Änderungen dieser Erklärung

Wir aktualisieren diese Erklärung, wann immer sich die Datenflüsse von
UltraTexter ändern, zum Beispiel wenn eine Funktion hinzukommt, die einen
Server kontaktiert. Version und Datum am Anfang kennzeichnen den aktuellen
Text; frühere Fassungen sind im Quellcode-Repository des Projekts verfügbar.
