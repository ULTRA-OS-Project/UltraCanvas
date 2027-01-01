# Datenschutzerklärung — UltraMail

**Version 1.5 (Entwurf zur rechtlichen Prüfung) · 1. Januar 2027**

Diese Erklärung beschreibt, welche personenbezogenen Daten die Anwendung
**UltraMail** verarbeitet, wo diese Verarbeitung stattfindet, welche Dritten
sie zu welchem Zweck kontaktiert und welche Rechte Sie nach der
Datenschutz-Grundverordnung (DSGVO) haben. Sie wird unter www.ultraos.eu
veröffentlicht und gilt für UltraMail unter Linux, Windows, macOS und
ULTRA OS. Sie gilt nicht für die Website selbst, für andere
ULTRA-OS-Anwendungen oder für Online-Dienste von ULTRA OS wie den UltraStore,
das ULTRA-OS-Konto und die ULTRA OS Cloud.

> **Prüfstatus.** Dieser Text wurde aus dem Quellcode und der Dokumentation
> von UltraMail 0.10.119 erstellt. Er hat keine offenen Angaben mehr, ist aber
> noch nicht anwaltlich geprüft. In der Prüfung zu bestätigen: dass kein
> Datenschutzbeauftragter zu benennen ist (§ 38 BDSG; andernfalls nennt
> Abschnitt 1 die Kontaktdaten); wer den Anmeldedienst hostet und ob Abschnitt
> 5.2 dieses Unternehmen nennen muss; und der Speicheranbieter hinter der
> ULTRA OS Cloud (Abschnitt 5.6), bevor dieser Dienst öffnet.

## 1. Verantwortlicher

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Deutschland

E-Mail: [info@ultraos.eu](mailto:info@ultraos.eu)

## 2. Das Wichtigste in Kürze

- UltraMail ist ein E-Mail-Programm, das **auf Ihrem eigenen Rechner** läuft.
  Ihre Konten, Passwörter, Nachrichten, Anhänge und Kontakte werden auf Ihrem
  Gerät gespeichert, verschlüsselt, und nirgendwo sonst.
- UltraMail verbindet sich mit den **Servern Ihres E-Mail-Anbieters**, um
  Ihre Post abzurufen und zu versenden. Dafür ist ein E-Mail-Programm da.
- UltraMail hat **kein Benutzerkonto bei uns**, sendet uns **keine
  Nutzungsstatistiken, Absturzberichte oder Telemetrie**, enthält **keine
  Werbung** und führt **keine Update-Prüfung** durch, die unsere Server
  kontaktieren würde. Die ULTRA OS Development GmbH erhält, speichert oder
  sieht weder Ihre Post noch Ihre Kontakte oder Ihre Passwörter. Zwei
  Funktionen nutzen einen Server von uns: Die Anmeldung im Browser bei Gmail,
  Outlook oder Yahoo läuft über unseren Anmeldedienst, der keine Adresse und
  kein Token speichert (Abschnitt 5.2), und eine Datei wird bei uns
  gespeichert, wenn Sie sie selbst in ein Konto bei der ULTRA OS Cloud
  hochladen (Abschnitt 5.6).
- UltraMail kontaktiert für bestimmte Funktionen eine kleine Zahl **anderer
  Server** (Ermittlung der Servereinstellungen Ihres Anbieters, Anmeldung bei
  Gmail, Outlook oder Yahoo, Herunterladen von Absender-Symbolen, Laden von
  Bildern in HTML-Mails, Anhängen eines Cloud-Links, Abbestellen einer
  Mailingliste). Jeder ist in Abschnitt 5 aufgeführt, zusammen mit der
  Einstellung, die ihn abschaltet, wo es eine gibt.
- UltraMail ist quelloffene Software. Jeder kann diese Aussagen am Quellcode
  nachprüfen.

## 3. Was UltraMail auf Ihrem Gerät speichert

Alles Folgende liegt im Datenordner von UltraMail auf Ihrem Rechner:
`~/.local/share/UltraMail/` unter Linux,
`~/Library/Application Support/UltraMail/` unter macOS und
`%APPDATA%\UltraMail\` unter Windows - bzw. auf jedem dieser Systeme
`$XDG_DATA_HOME/UltraMail/`, wenn diese Variable gesetzt ist. Versionen vor
0.10.52 legten den Ordner auch unter macOS in `~/.local/share/UltraMail/` ab;
der erste Start einer späteren Version verschiebt ihn vollständig an den
neuen Ort.

| Daten | Was es ist | Wo |
|---|---|---|
| Kontoeinstellungen | Ihr Name, Ihre E-Mail-Adresse, Servernamen, Ports und Verschlüsselungseinstellungen Ihres Anbieters, Ihre Signatur, das Abrufintervall | `mail.db`, verschlüsselt (siehe 3.1) |
| Zugangsdaten | Ihr Kontopasswort, App-Passwort oder die OAuth2-Token aus der Anmeldung im Browser; das S/MIME-Zertifikat mit privatem Schlüssel, falls Sie eines für signierte und verschlüsselte Post importieren (siehe 5.11) | `vault/ultramail.vault`, verschlüsselt (siehe 3.1) |
| Nachrichten | Die Kopfzeilen der Nachrichten in Ihren Ordnern (der Index) und der vollständige Inhalt (Text, HTML, Anhänge) der von UltraMail abgerufenen Nachrichten, eine Datei je Nachricht | `mail.db`, `mail/<Konto>/`, verschlüsselt (siehe 3.1) |
| Anhänge | Ein Anhang, den Sie öffnen, wird als unverschlüsselte Kopie für die Anzeige ausgepackt; diese Kopien werden bei jedem Start entfernt | `cache/attachments/` |
| Postausgang | Von Ihnen geschriebene und gesendete Nachrichten, bis der Server sie angenommen hat | `outbox.db`, verschlüsselt (siehe 3.1) |
| Entwürfe | Nachrichten, die Sie ohne Senden geschlossen und behalten haben („Diese E-Mail im Entwürfe-Ordner speichern?“), mit ihren Anhängen, bis Sie sie senden oder löschen. An Ihren Mailserver werden sie nicht übertragen | `drafts.db`, verschlüsselt (siehe 3.1) |
| Kontakte | Ihr Adressbuch: Namen, E-Mail-Adressen, Telefonnummern, Organisationen und Notizen, die Sie eingeben, sowie die aus Ihrer eigenen Post abgeleiteten Angaben „wartet auf Antwort“ und „angeschrieben“. Zwei Arten von Kontakten legt UltraMail selbst an: die Personen, denen Sie schreiben, und bekannte Dienste (ein Shop, ein Paketdienst), deren Post Ihr Mailserver als echt bestätigt hat. Andere Absender werden nicht aufgenommen. Die Adresse eines Kontakts, den Sie löschen, merkt sich UltraMail, damit eingehende Post ihn nicht wieder anlegt | `contacts.db`, verschlüsselt (siehe 3.1) |
| Absender-Symbole | Symbole der Dienste und Websites, die Ihnen schreiben (siehe 5.4) | `cache/sender-icons/` |
| Einstellungen | Ihre Einstellungen, darunter die Adressen der Absender, denen Sie vertrauen oder die Sie blockieren, welche Absender Bilder aus dem Netz laden dürfen und welchen Websites Sie vertrauen | `preferences.ini` |
| Eigenes Wörterbuch | Die Wörter, die Sie beim Schreiben dem Wörterbuch hinzufügen. Die Rechtschreibung wird auf Ihrem Rechner geprüft, von der Prüfung von Windows oder macOS oder mit den unter Linux installierten Wörterbüchern; UltraMail überträgt dafür keinen Text. Die Datei teilen sich die UltraCanvas-Anwendungen | `UltraCanvas/UserDictionary.txt` neben dem UltraMail-Ordner |
| Ersetzungsliste | Die Abkürzungen, die Sie selbst eintragen, und der Text, der sie bei der Eingabe ersetzt („mfg“ → „Mit freundlichen Grüßen“), unverschlüsselt gespeichert. Die Datei teilen sich die UltraCanvas-Anwendungen | `UltraCanvas/ReplacementList.txt` neben dem UltraMail-Ordner |
| Cloud-Speicherkonten | Die Cloud-Speicherkonten, die Sie für „Cloud-Link anhängen“ hinzufügen (siehe 5.6) | `cloud.db`, verschlüsselt (siehe 3.1) |
| OAuth-Client-Registrierung | Falls Sie einen eigenen OAuth-Client bei Google, Microsoft oder Yahoo registrieren oder einen anderen Anmeldedienst benennen: dessen Client-ID und Secret, die Adresse des Dienstes | `oauth.ini` |
| Zeitprotokoll | Ein Protokoll, was UltraMail gerade tut und wie lange jeder Schritt dauert, zur Leistungsdiagnose. Es nennt Konten, Ordner und Zeiten, keine Nachrichteninhalte. Es wird bei jedem Start geleert und verlässt Ihr Gerät nie. `ULTRAMAIL_TRACE=0` schaltet es ab | `trace.log` |
| Letzte Verbindung | Der Zeitpunkt, zu dem UltraMail zuletzt einen Mailserver erreicht hat | `last-connected` |
| Absturzabbild (nur Windows) | Stürzt UltraMail ab: das Speicherabbild des Programms in diesem Moment, das Windows zur Diagnose schreibt. Es kann Teile der gerade geöffneten Nachrichten enthalten. Es bleibt auf Ihrem Gerät, solange Sie es nicht selbst weitergeben | `%LOCALAPPDATA%\UltraCanvas\CrashDumps\` |

Was die Tabelle nicht als verschlüsselt bezeichnet, ist eine einfache Datei,
die Ihr Benutzerkonto auf dem Rechner lesen kann.

Eigene OpenPGP-Schlüssel bewahrt UltraMail nicht auf: Für OpenPGP verwendet
es die Schlüssel im GnuPG-Schlüsselbund auf Ihrem Rechner (siehe 5.11).

### 3.1 Wie Zugangsdaten und gespeicherte Post geschützt sind

Passwörter und Anmelde-Token werden nie in die Kontoeinstellungen
geschrieben. Sie liegen in einer verschlüsselten Tresordatei (Schlüssel
abgeleitet mit Argon2id, Inhalt verschlüsselt mit XChaCha20-Poly1305). Der
Tresor wird auf eine von zwei Arten entsperrt:

- mit einer **Geräteschlüsseldatei** daneben, die nur Ihr Benutzerkonto auf
  dem Rechner lesen kann (die Voreinstellung; UltraMail startet dann ohne
  Nachfrage); oder
- mit einem **Hauptpasswort**, das Sie unter
  *Einstellungen → Datenschutz → Hauptpasswort* festlegen. Es wird nie
  gespeichert, der Geräteschlüssel wird entfernt, und UltraMail fragt bei
  jedem Start danach, bevor es etwas liest. Wenn Sie es vergessen, kann
  niemand, auch wir nicht, den Inhalt des Tresors wiederherstellen; Sie
  richten die Konten neu ein.

Auch die gespeicherte Post ist verschlüsselt. Der Postfach-Index, das
Adressbuch, der Postausgang und die Cloud-Konten sind verschlüsselte
Datenbankdateien, und jede heruntergeladene Nachricht ist eine als Ganzes
verschlüsselte Datei (XChaCha20-Poly1305), unter einem zufälligen
Speicherschlüssel, der im Tresor liegt. Diese Dateien zeigen nichts, wenn man
sie mit einem anderen Programm öffnet oder einzeln kopiert. Mit dem
Geräteschlüssel kann die Post lesen, wer Ihren gesamten Datenordner lesen
kann (die Dateien und den Schlüssel); mit einem Hauptpasswort öffnet sie
nichts auf dem Rechner ohne dieses. Ein Datenordner aus einer Version vor
0.10.78 wird beim ersten Start einer späteren umgestellt.

### 3.2 Wer diese Daten lesen kann

Nur Sie und jeder, der Zugriff auf Ihr Benutzerkonto auf dem Rechner oder auf
eine Sicherung des gesamten Datenordners hat; mit einem Hauptpasswort nur,
wer auch dieses kennt. UltraMail lädt den Datenordner nirgendwohin hoch,
synchronisiert oder kopiert ihn nicht.

Das Entfernen eines Kontos in UltraMail löscht alles, was UltraMail für dieses
Konto auf Ihrem Rechner aufbewahrt: seine Nachrichten, seine Entwürfe und die
im Postausgang wartenden Nachrichten, seine Einstellungen und seine
Zugangsdaten - das Passwort, die Anmelde-Token und das S/MIME-Zertifikat mit
privatem Schlüssel. Was in diesem Moment nicht gelöscht werden kann, weil der
Tresor gesperrt ist oder gerade Post abgerufen wird, wird beim nächsten Start
von UltraMail oder beim nächsten Öffnen des Tresors gelöscht. Das Adressbuch
gehört allen Ihren Konten gemeinsam und bleibt erhalten. Die Post auf dem
Server Ihres Anbieters ist nicht betroffen. Das Löschen des Datenordners
entfernt alles, was UltraMail kennt.

### 3.3 Unsere Rolle

Da diese Verarbeitung auf Ihrem Gerät, unter Ihrer Kontrolle und zu Ihren
eigenen Zwecken stattfindet, ist die ULTRA OS Development GmbH für diese
Daten **nicht Verantwortlicher** im Sinne von Art. 4 Nr. 7 DSGVO. Wir
beschreiben sie hier der Transparenz halber und weil die Plattformen und
Stores, über die UltraMail verbreitet wird, eine Datenschutzerklärung
verlangen.

## 4. Daten, die UltraMail an Ihren E-Mail-Anbieter sendet

Um seine Aufgabe zu erfüllen, verbindet sich UltraMail mit den Servern des von
Ihnen eingerichteten E-Mail-Anbieters und übermittelt:

- Ihre Zugangsdaten (Passwort, App-Passwort oder OAuth2-Token) zur Anmeldung;
- die Nachrichten, die Sie senden, mit Empfängern, Betreff, Text und Anhängen;
- Anfragen nach Ihren Ordnern, Nachrichtenkopfzeilen, Nachrichteninhalten und
  Markierungen (gelesen, beantwortet, gelöscht) sowie die Änderungen, die Sie
  daran vornehmen.

Der Posteingangsserver ist ein IMAP- oder ein JMAP-Server, der
Postausgangsserver ein SMTP-Server (ein JMAP-Konto ohne einen solchen sendet
über JMAP).

**Empfänger:** Ihr E-Mail-Anbieter als eigener Verantwortlicher. Für den
Umgang mit Ihrer Post gilt dessen Datenschutzerklärung. **Verschlüsselung:**
UltraMail verwendet standardmäßig für jede Verbindung TLS und prüft das
Zertifikat des Servers. **Rechtsgrundlage:** Dies ist der Dienst, den Sie mit
dem Hinzufügen des Kontos anfordern (Art. 6 Abs. 1 lit. b DSGVO).
**Einstellung:** keine; ohne diese Verbindung kann UltraMail nicht arbeiten.

## 5. Weitere Server, die UltraMail kontaktiert, und warum

### 5.1 Ermittlung der Servereinstellungen Ihres Anbieters (Kontoeinrichtung)

Beim Hinzufügen eines Kontos ermittelt UltraMail die Servereinstellungen aus
Ihrer Adresse. Für die häufigsten Anbieter (Gmail, Outlook, Yahoo, iCloud,
GMX, web.de, mailbox.org, Posteo und andere) nutzt es eine eingebaute Tabelle
und kontaktiert niemanden. Für jede andere Domain fragt es in dieser
Reihenfolge:

1. Ob Ihr Anbieter JMAP anbietet: eine DNS-Abfrage des SRV-Eintrags
   `_jmap._tcp` Ihrer Domain über den Resolver Ihres Systems und
   `https://<Ihre Domain>/.well-known/jmap` (oder der Rechner, den der
   SRV-Eintrag nennt) — die Server Ihres eigenen Anbieters.
2. `https://autoconfig.<Ihre Domain>/mail/config-v1.1.xml` und
   `https://<Ihre Domain>/.well-known/autoconfig/mail/config-v1.1.xml` — die
   Server Ihres eigenen Anbieters.
3. `https://autoconfig.thunderbird.net/v1.1/<Ihre Domain>` — die
   Thunderbird-Anbieterdatenbank, betrieben von der MZLA Technologies
   Corporation (Mozilla). Für die Anfrage gilt die Datenschutzerklärung von
   Mozilla.

**Alle diese Anfragen enthalten nur die Domain Ihrer Adresse**
(`example.com`), nie die Adresse selbst. Das Autoconfig-Format erlaubt einem
Programm, die vollständige Adresse mitzusenden; UltraMail tut das nicht.
Antwortet keine davon, zeigt UltraMail eine Seite für die
Servereinstellungen und verbindet sich mit den Servern, die Sie dort
eintragen.

**Übermittelte Daten:** die Domain Ihrer E-Mail-Adresse und Ihre
IP-Adresse. **Zweck:** das Konto einzurichten, ohne
Sie nach Servereinstellungen zu fragen. **Rechtsgrundlage:** Art. 6 Abs. 1
lit. b und f DSGVO; die Abfrage erfolgt einmalig bei der Einrichtung.
**Einstellung:** keine, aber Sie können die Abfrage abbrechen und die
Servereinstellungen von Hand eingeben; die Abfrage unterbleibt dann.

### 5.2 Anmeldung bei Google, Microsoft oder Yahoo (OAuth2)

Gmail-, Outlook-/Microsoft-365- und Yahoo-Konten melden sich über die
Einwilligungsseite des Anbieters in Ihrem Webbrowser an (OAuth2 Authorization
Code mit PKCE). UltraMail öffnet die Seite, Sie melden sich beim Anbieter an,
und der Anbieter übergibt UltraMail ein Token, das im Tresor gespeichert und
für IMAP und SMTP verwendet wird. Ihr Anbieter-Passwort sieht UltraMail nie.

Die Anmeldung läuft über den **ULTRA OS Anmeldedienst** unter
`oauth-callback.ultraos.eu`, betrieben von der ULTRA OS Development GmbH (der
in Abschnitt 1 genannten Verantwortlichen): Er hält die
OAuth-Client-Registrierung, mit der sich UltraMail anmeldet (so dass kein
Geheimnis im Programm steckt), und er ist die Adresse, an die der Anbieter
Ihren Browser nach der Zustimmung zurückschickt. UltraMail übermittelt ihm den
Namen des Anbieters, die von Ihnen eingegebene E-Mail-Adresse (als
Anmeldehinweis) und eine einmalige PKCE-Prüfsumme; der Anbieter übermittelt
ihm einen einmaligen Autorisierungscode; UltraMail tauscht diesen Code, und
später das Refresh-Token, über den Dienst ein. Der Dienst hält eine Anmeldung
höchstens zehn Minuten im Arbeitsspeicher und speichert nichts - kein Token,
keine Adresse - auf der Festplatte; sein Webserver protokolliert die üblichen
Verbindungsdaten (Ihre IP-Adresse, Zeitpunkt, Pfad), löscht das Protokoll
nach 14 Tagen und hält den Autorisierungscode daraus heraus. Ist die Anmeldung so
eingerichtet, dass sie direkt mit einem eigenen OAuth-Client läuft (wie das
geht, beschreibt die Dokumentation des Projekts), wird der Dienst nicht
kontaktiert.

**Übermittelte Daten:** die von Ihnen eingegebene E-Mail-Adresse (als
Anmeldehinweis) und alles, was Sie auf der Seite des Anbieters eingeben, an
den Anbieter; der Name des Anbieters, diese Adresse, der einmalige Code und
die Tokens im Durchlauf sowie Ihre IP-Adresse an den Anmeldedienst.
**Empfänger:** Google, Microsoft oder Yahoo als eigener Verantwortlicher
(welches Unternehmen der Gruppe in Ihrem Land verantwortlich ist, nennt die
Datenschutzerklärung des Anbieters); und die ULTRA OS Development GmbH als
Betreiberin des Anmeldedienstes (Abschnitt 1).
**Rechtsgrundlage:** Art. 6 Abs. 1 lit. b DSGVO; der Anbieter verlangt
dieses Verfahren, und der Dienst ist der Weg, auf dem UltraMail es
durchführt. Für das Verbindungsprotokoll: Art. 6 Abs. 1 lit. f DSGVO, unser
Interesse am sicheren Betrieb des Dienstes. **Einstellung:** Wo der Anbieter
ein App-Passwort anbietet, können Sie stattdessen dieses verwenden; dann sind
weder die Anmeldung im Browser noch der Dienst beteiligt. Den Zugriff von
UltraMail können Sie jederzeit in den Einstellungen Ihres Kontos beim
Anbieter widerrufen.

**Google-Nutzerdaten.** Bei einem so angemeldeten Gmail-Konto erhält
UltraMail Ihre Gmail-Nachrichten und sendet in Ihrem Namen Post über die
Server von Google. Es verwendet diese Daten nur, um Ihre Post auf Ihrem Gerät
anzuzeigen, zu durchsuchen, zu ordnen und zu senden, wie in dieser Erklärung
beschrieben. Ihre Post wird nur auf Ihrem Gerät gespeichert, nicht an uns
übertragen, nicht verkauft oder an andere weitergegeben, nicht für Werbung
verwendet und von niemandem bei der ULTRA OS Development GmbH gelesen. Die
Tokens laufen wie oben beschrieben durch den Anmeldedienst und werden dort
nicht gespeichert. Die Verwendung der von Google-APIs
erhaltenen Informationen durch UltraMail entspricht der
[Google API Services User Data Policy](https://developers.google.com/terms/api-services-user-data-policy),
einschließlich der Anforderungen zur eingeschränkten Nutzung (Limited Use).

**Yahoo-Nutzerdaten.** Bei einem Yahoo-Konto erhält UltraMail Ihre Nachrichten
aus Yahoo Mail von den Servern von Yahoo und sendet in Ihrem Namen Post über
sie. Es verwendet diese Daten nur, um Ihre Post auf Ihrem Gerät anzuzeigen, zu
durchsuchen, zu ordnen und zu senden, und für die Funktionen auf Ihrem Gerät,
die Abschnitt 5.5 beschreibt. Auf die Yahoo-Kontakte und den Yahoo-Kalender
greift es nicht zu. Ihre Post wird nur auf Ihrem Gerät gespeichert, nicht an
uns übertragen, nicht verkauft oder an andere weitergegeben, nicht für
Werbung, für Nutzerprofile oder Zielgruppen oder auf andere Weise zum
Geldverdienen verwendet und von niemandem bei der ULTRA OS Development GmbH
gelesen. Die Tokens der Anmeldung im Browser laufen wie oben beschrieben durch
den Anmeldedienst und werden dort nicht gespeichert.

### 5.3 Bilder in HTML-Mails („externe Bilder“)

Eine Nachricht kann auf Bilder verweisen, die auf dem Webserver des Absenders
liegen. Das Laden eines solchen Bildes verrät diesem Server, dass und wann die
Nachricht geöffnet wurde, und Ihre IP-Adresse; Werbe-Mails nutzen das, um
Öffnungen nachzuverfolgen. UltraMail lädt externe Bilder von unbekannten
Absendern deshalb **standardmäßig nicht**. Die Voreinstellung
(*Einstellungen → Datenschutz → Bilder*) ist *nur vertrauenswürdige
Absender*: Bilder laden automatisch nur von Personen in Ihrem Adressbuch, von
Absendern, die Sie mit „Immer von …“ erlaubt haben, und von Websites, die Sie
als vertrauenswürdig eingetragen haben. Bei allen anderen fragt eine Leiste im
Lesebereich jedes Mal nach. Sie können die Einstellung auf *nie* oder *immer*
ändern; auch *immer* lässt Junk und verdächtige Mails aus.

**Übermittelte Daten:** Ihre IP-Adresse und die Adresse des Bildes an den
Server, der das Bild bereitstellt, in dem Moment, in dem Sie (oder die
Einstellung) es laden. **Empfänger:** der Absender oder dessen
Hosting-Anbieter. **Rechtsgrundlage:** Ihre Entscheidung (Art. 6 Abs. 1
lit. a DSGVO). **Einstellung:** *Einstellungen → Datenschutz → Bilder*.

### 5.4 Absender-Symbole

Neben jedem Absender zeigt UltraMail ein Abzeichen: für etwa 400 bekannte
Dienste (Banken, Shops, Paketdienste, soziale Netzwerke …) deren Symbol, für
alle anderen ein Monogramm. Dabei kommen zwei optionale Downloads vor:

- **Symbole bekannter Dienste.** Wenn ein bekannter Dienst zum ersten Mal in
  Ihrem Posteingang erscheint, lädt UltraMail dessen Symbol (Favicon) einmal
  von der Website des Dienstes selbst herunter — zum Beispiel
  `https://www.paypal.com/favicon.ico`. Der Webserver des Dienstes erfährt
  Ihre IP-Adresse und dass eine Installation von UltraMail sein Symbol
  angefordert hat. Er erfährt **nicht**, welche Nachricht Sie erhalten haben
  oder wie Ihre E-Mail-Adresse lautet. Das Symbol wird danach im Cache
  behalten.
- **Website-Symbole anderer Absender.** Für einen Absender, der kein
  bekannter Dienst ist, kann UltraMail die Startseite der Domain, von der er
  schreibt, lesen, um das Symbol der Website zu finden. Der Webserver des
  Absenders erfährt, dass jemand mit Ihrer IP-Adresse seine Startseite
  aufgerufen hat, nicht aber welche Nachricht oder wer Sie sind. Das geschieht
  höchstens einmal pro Woche und Domain, nur für Mails, die die Spam- und
  Phishing-Prüfung von UltraMail bestanden haben, und nie für den
  Junk-Ordner.

Beide Downloads sind **standardmäßig ausgeschaltet**: Eine neue
Installation kontaktiert niemanden außer Ihrem E-Mail-Anbieter, bis Sie sie
unter *Einstellungen → Datenschutz → Absendersymbole* getrennt einschalten
(*Die Symbole bekannter Absender herunterladen*; *Website-Symbole anderer
Absender anzeigen*). Ist der erste Schalter aus, wird für Abzeichen gar nichts
heruntergeladen. Bereits heruntergeladene Symbole werden weiter angezeigt, bis
Sie den Cache-Ordner löschen.

**Übermittelte Daten:** Ihre IP-Adresse und eine Anfrage nach dem Symbol oder
der Startseite. **Empfänger:** die Betreiber der jeweiligen Websites.
**Rechtsgrundlage:** Ihre Einwilligung, erteilt durch Einschalten des
Schalters und widerrufen durch Ausschalten (Art. 6 Abs. 1 lit. a DSGVO).
**Einstellung:** *Einstellungen → Datenschutz → Absendersymbole*.

### 5.5 Spam- und Phishing-Prüfung und andere Funktionen, die Ihre Post lesen

UltraMail bewertet jede eingehende Nachricht auf Anzeichen von Spam und
Phishing (gefälschte Absenderdomains, Aufforderungen zur Eingabe von
Zugangsdaten, von Ihrem eigenen Mailserver gemeldete fehlgeschlagene
DKIM-/SPF-/DMARC-Prüfungen und andere) und zeigt ein Warnabzeichen. **Diese
Prüfung läuft vollständig auf Ihrem Gerät.** Kein Nachrichteninhalt, keine
Adresse und kein Link wird an uns oder an einen Reputationsdienst gesendet.

Auch die anderen Funktionen, die Ihre Nachrichten lesen, arbeiten nur auf
Ihrem Gerät: die Suche, der Zähler „Wartet auf Antwort“, die Kontakte, die
UltraMail selbst anlegt (Abschnitt 3), die Schaltfläche, die einen Einmalcode
aus einer Nachricht kopiert, und das Erkennen von Mailinglisten, die Sie
abbestellen können (Abschnitt 5.10).

### 5.6 Einen Cloud-Link anhängen

*Cloud-Link…* im Fenster zum Schreiben lädt eine Datei in ein
Cloud-Speicherkonto von Ihnen hoch oder wählt eine dort vorhandene aus und
fügt ihren Freigabelink in die Nachricht ein. Hinzufügen können Sie Konten bei
Nextcloud / ownCloud, Dropbox, OneDrive, Google Drive, der ULTRA OS Cloud,
Cloudflare R2 (ein eigener Bucket) oder auf einem WebDAV-, FTP- oder
SFTP-Server. UltraMail kontaktiert einen solchen Dienst nur, wenn Sie die
Funktion verwenden. Die Datei und Ihre Zugangsdaten für diesen Dienst gehen an
den von Ihnen gewählten Dienst nach dessen eigener Datenschutzerklärung.
Dropbox, OneDrive und Google Drive melden sich wie in 5.2 beschrieben über den
Browser und den ULTRA OS Anmeldedienst an; dessen Empfänger und
Rechtsgrundlage gelten.

Die **ULTRA OS Cloud** ist ein Dienst der ULTRA OS Development GmbH. Wenn Sie
ein solches Konto hinzufügen, melden Sie sich unter `account.ultraos.eu` an,
und die Dateien, die Sie hochladen, werden bei uns gespeichert. Von selbst legt
UltraMail dort nie etwas ab. **Rechtsgrundlage:** Art. 6 Abs. 1 lit. b DSGVO.

### 5.7 Links, die Sie anklicken

Ein Link in einer Nachricht öffnet sich in Ihrem Webbrowser. Ab dann gelten
die Datenschutzerklärungen des Browsers und der verlinkten Website. UltraMail
prüft Links nicht gegen einen Online-Dienst; ein Link in einer Nachricht, die
seine eigene Prüfung als verdächtig eingestuft hat, fragt vor dem Öffnen
nach.

### 5.8 Benachrichtigungen und der Desktop-Feed

UltraMail meldet neue Post über die Benachrichtigungen Ihres Betriebssystems
(eine Benachrichtigung auf dem Bildschirm, die die neuen Nachrichten nennt)
und unter ULTRA OS über eine lokale Schnittstelle (UltraMessage) an die
Nachrichtenzentrale des Desktops. Das bleibt auf Ihrem Gerät.
*Einstellungen → Anzeige → Benachrichtigungen* schaltet die Benachrichtigung
ab.

### 5.9 Rechtschreibprüfung

Die Rechtschreibprüfung im Editor verwendet auf Ihrem Rechner installierte
Wörterbücher (Hunspell oder die Rechtschreibprüfung des Systems). Nichts, was
Sie tippen, wird irgendwohin gesendet.

### 5.10 Abbestellen einer Mailingliste

Ein Newsletter nennt in einer Kopfzeile seiner Nachrichten meist, wie man die
Liste verlässt. Wenn Sie bei einer solchen Nachricht *Abbestellen* wählen und
die Rückfrage bestätigen, tut UltraMail, was diese Kopfzeile vorsieht: Es
sendet eine Anfrage an die Webadresse, die der Absender genannt hat (das
„Ein-Klick“-Verfahren), oder öffnet die Abmeldeseite des Absenders in Ihrem
Browser, oder bereitet eine Nachricht an die Abmeldeadresse des Absenders
vor, die Sie selbst senden. Vor Ihrer Bestätigung wird nichts gesendet, und
nie von selbst.

**Übermittelte Daten:** Ihre IP-Adresse und die Adresse, die der Absender in
die Nachricht gesetzt hat und die in der Regel Ihr Abonnement kennzeichnet.
**Empfänger:** der Absender der Mailingliste oder sein Versanddienst. Das
Abbestellen zeigt dem Absender, dass Ihre Adresse gelesen wird; bei einer
Nachricht im Spam-Ordner weist UltraMail vor der Bestätigung darauf hin.
**Rechtsgrundlage:** Ihr Auftrag (Art. 6 Abs. 1 lit. a DSGVO).
**Einstellung:** keine nötig; es geschieht nur auf Ihre Aufforderung.

### 5.11 Signierte und verschlüsselte Post (S/MIME und OpenPGP)

UltraMail kann die Post, die Sie senden, signieren und verschlüsseln und die
Post, die Sie erhalten, prüfen und entschlüsseln. All das geschieht auf Ihrem
Gerät. Ein S/MIME-Zertifikat wird gegen die Zertifizierungsstellen geprüft,
denen Ihr Rechner bereits vertraut; UltraMail fragt keinen Online-Dienst, ob
ein Zertifikat noch gültig ist, und sucht keinen Schlüssel auf einem
Schlüsselserver. Für OpenPGP verwendet es die GnuPG-Installation und den
Schlüsselbund auf Ihrem Rechner. Eine Nachricht, die Sie signieren, enthält
Ihr Zertifikat oder nennt Ihren Schlüssel, wie das Signieren es verlangt; sie
geht an die Empfänger der Nachricht und an niemanden sonst.

### 5.12 Ein Proxy

Ist ein Proxy eingestellt - unter *Einstellungen → Mail → Proxy* (der Proxy,
den alle ULTRA-OS-Anwendungen teilen) oder ein SOCKS-Proxy in den
Einstellungen Ihres Systems -, laufen die Verbindungen von UltraMail zu Ihren
Mailservern und zur Anmeldung über ihn. Der Betreiber des Proxys sieht, mit
welchen Servern Sie sich wann verbinden; der Inhalt bleibt zwischen UltraMail
und dem Server mit TLS verschlüsselt.

### 5.13 App-Stores (Installation und Updates)

Wenn Sie UltraMail aus einem App-Store installieren (etwa dem Microsoft
Store), wickelt der Betreiber des Stores den Download, die Updates und eine
etwaige Zahlung nach seiner eigenen Datenschutzerklärung ab. Der Betreiber
kann außerdem Diagnosedaten zu den von ihm ausgelieferten Anwendungen
erheben, etwa Absturzberichte, entsprechend den Diagnoseeinstellungen Ihres
Betriebssystems. Vom Store erhalten wir die Statistiken, die er jedem
Herausgeber bereitstellt (zum Beispiel Zahlen der Downloads und der Fehler);
identifizieren können wir Sie daraus nicht.

Unser eigener UltraStore und die Downloads auf ultraos.eu sind Dienste von
uns. Wenn Sie UltraMail dort holen, erhalten deren Webserver die
Verbindungsdaten, die jede Website erhält (Ihre IP-Adresse, Zeitpunkt, Datei).
Das geschieht im Store oder in Ihrem Browser; UltraMail selbst kontaktiert sie
nicht.

## 6. Was wir nicht tun

UltraMail

- legt kein Benutzerkonto bei der ULTRA OS Development GmbH an und verlangt
  keines;
- sendet keine Nutzungsstatistiken, Analysen, Absturzberichte oder
  Diagnosedaten an uns oder andere;
- prüft nicht auf Updates, indem es unsere Server kontaktiert;
- zeigt keine Werbung und enthält keine Werbe- oder Tracking-SDKs Dritter;
- liest Ihre Nachrichten zu keinem anderen Zweck als sie Ihnen anzuzeigen und
  für die Funktionen auf Ihrem Gerät, die Abschnitt 5.5 beschreibt;
- verkauft Ihre Daten nicht und legt sie niemandem offen, über die in den
  Abschnitten 4 und 5 beschriebenen Verbindungen hinaus.

UltraMail sendet nur in zwei Fällen Daten an uns: über den Anmeldedienst,
dessen Verbindungsprotokoll nach 14 Tagen gelöscht wird (Abschnitt 5.2), und
wenn Sie selbst eine Datei in einem Konto der ULTRA OS Cloud speichern
(Abschnitt 5.6).

## 7. Ihre Rechte

Nach der DSGVO haben Sie das Recht auf Auskunft (Art. 15), Berichtigung
(Art. 16), Löschung (Art. 17), Einschränkung der Verarbeitung (Art. 18),
Datenübertragbarkeit (Art. 20) und Widerspruch (Art. 21), das Recht, eine
Einwilligung jederzeit mit Wirkung für die Zukunft zu widerrufen (Art. 7
Abs. 3; es genügt, die Einstellung auszuschalten), sowie das Recht auf
Beschwerde bei einer Aufsichtsbehörde (Art. 77). Die für uns zuständige
Behörde ist die Landesbeauftragte für Datenschutz und Informationsfreiheit
Nordrhein-Westfalen, Kavalleriestraße 2–4, 40213 Düsseldorf.

Da UltraMail Ihre Daten auf Ihrem eigenen Gerät speichert, üben Sie diese
Rechte unmittelbar in der Anwendung aus: Sie können alles selbst lesen,
berichtigen und löschen, und die Post eines IMAP- oder JMAP-Kontos bleibt auf
dem Server Ihres Anbieters, wo jedes andere E-Mail-Programm sie abrufen kann.
Für Daten, die Ihr E-Mail-Anbieter, Google, Microsoft, Yahoo,
Mozilla oder die Betreiber der in Abschnitt 5 genannten Websites halten,
wenden Sie sich bitte an diese; sie sind für diese Verarbeitung die
Verantwortlichen.

Wegen der Daten, die unser Anmeldedienst verarbeitet, und bei Fragen zu dieser
Erklärung schreiben Sie an [info@ultraos.eu](mailto:info@ultraos.eu).

## 8. Kinder

UltraMail ist ein allgemeines E-Mail-Programm und richtet sich nicht an
Kinder. Es erhebt für uns keine Daten über seine Nutzer, und eine
Altersprüfung findet nicht statt.

## 9. Änderungen dieser Erklärung

Wir aktualisieren diese Erklärung, wann immer sich die Datenflüsse von
UltraMail ändern, etwa wenn eine Funktion hinzukommt, die einen Server
kontaktiert. Version und Datum am Anfang kennzeichnen den aktuellen Text;
frühere Fassungen sind im Quellcode-Repository des Projekts verfügbar.
