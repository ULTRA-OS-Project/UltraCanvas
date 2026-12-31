# Datenschutzerklärung — ChatCube

**Version 0.2 (Entwurf zur rechtlichen Prüfung) · 30. Dezember 2026**

Diese Erklärung beschreibt, welche personenbezogenen Daten der Messenger
**ChatCube** verarbeitet, wo das geschieht, wer sie zu welchem Zweck erhält und
welche Rechte Sie nach der Datenschutz-Grundverordnung (DSGVO) haben. Sie gilt
für zweierlei:

- die **Anwendung ChatCube** unter Linux, Windows, macOS, Android, auf iPhone und
  iPad und unter ULTRA OS; und
- das **ChatCube-Relay** unter `relay-chatcube.ultraos.eu`, den Server, den die
  ULTRA OS Development GmbH dafür betreibt.

Sie wird unter www.ultraos.eu veröffentlicht. Sie gilt nicht für die Website
selbst, für andere ULTRA-OS-Anwendungen, für Ihr ULTRA-OS-Konto und die ULTRA OS
Cloud, für die anderen Messenger, die Sie mit ChatCube verbinden können, oder für
ein Relay, das jemand anderes betreibt; diese haben jeweils eine eigene Erklärung.
Die Regeln für die Nutzung von ChatCube stehen in den Nutzungsbedingungen.

> **Prüfstatus.** Dieser Text wurde aus dem Quellcode und der Dokumentation von
> ChatCube 0.1.96 und seinem Relay 1.18.0 erstellt. Die Angaben in eckigen
> Klammern (`[…]`) sind auszufüllen, und der gesamte Text ist vor der
> Veröffentlichung anwaltlich zu prüfen. Die offenen Fragen stehen im
> Projektarchiv (Docs/Legal/Terms/README.md).

## 1. Verantwortlicher

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Deutschland

E-Mail: [privacy@ultraos.eu]  
Geschäftsführung: […]  
Handelsregister: […]  
Datenschutzbeauftragter: [Name und Kontakt, oder „keiner, da keine Pflicht zur
Bestellung besteht“ - in der rechtlichen Prüfung bestätigen]

## 2. Das Wichtigste in Kürze

- **Wir können Ihre Nachrichten nicht lesen.** Nachrichten, Bilder, Dateien und
  Anrufe zwischen ChatCube-Nutzern werden auf dem Gerät des Absenders
  verschlüsselt und auf dem des Empfängers entschlüsselt. Unser Relay gibt
  weiter, was es nicht öffnen kann.
- **Einiges über Sie weiß unser Relay**: den Namen, den Sie wählen, Ihre
  E-Mail-Adresse und Telefonnummer, Ihre Kontakte, Ihre Gruppen mit Namen und
  Beschreibung, Ihre Geräte, und von wem und für wen eine wartende Nachricht ist.
  Abschnitt 4 zählt alles auf.
- Ihre Chats sind **auf Ihren eigenen Geräten** gespeichert. Eine Nachricht wartet
  auf dem Relay nur, bis Ihr Gerät sie abgeholt hat, höchstens 30 Tage.
- **Eine Ausnahme von „können wir nicht lesen“**: Schalten Sie die
  *Kontowiederherstellung* ein, bewahrt das Relay eine Kopie Ihres Schlüssels
  auf, die wir technisch öffnen könnten. Sie ist ausgeschaltet, bis Sie sie
  einschalten.
- **Wer eine Nachricht von Ihnen erhalten hat, kann sie melden.** Dann erreicht uns
  ihr Text, von diesem Gerät aus (4.8).
- ChatCube zeigt **keine Werbung** und sendet uns **keine Nutzungsstatistiken,
  Absturzberichte oder Telemetrie**. Wir verkaufen Ihre Daten nicht und bilden
  keine Profile.
- Verbinden Sie **andere Messenger** (Telegram, Matrix, Signal und weitere),
  spricht ChatCube direkt mit ihnen. Diese Chats laufen nicht über uns.
- Einige Funktionen kontaktieren **andere Server**, etwa OpenStreetMap für
  Karten. Abschnitt 5 nennt jeden davon mit seiner Einstellung.
- ChatCube und sein Relay sind quelloffene Software. Jeder kann diese Aussagen am
  Quellcode nachprüfen.

## 3. Was ChatCube auf Ihrem Gerät speichert

Alles Folgende liegt im Datenordner von ChatCube: `~/.local/share/ChatCube` unter
Linux, `%APPDATA%\ChatCube` unter Windows, `~/Library/Application Support/ChatCube`
unter macOS und im privaten Speicher der Anwendung auf Android, iPhone und iPad.
Die Fassung aus dem Mac App Store bewahrt es in ihrem eigenen Container auf.

| Daten | Was es ist | Wo, und wie es geschützt ist |
|---|---|---|
| Ihre Schlüssel | Der Schlüssel Ihrer ChatCube ID, der Schlüssel dieses Geräts, Ihre E-Mail-Adresse und Telefonnummer, das Geheimnis Ihres Authenticators für die Anmeldung und der Schlüssel, mit dem Ihre Chats verschlüsselt sind | `direct/direct.vault`, verschlüsselt (siehe 3.1) |
| Chats und Kontakte | Ihre ChatCube-Kontakte, Gruppen, Nachrichten und Nachrichten, die noch zu senden sind | `direct/direct.sqlite3`, verschlüsselt mit einem Schlüssel aus dem Tresor |
| Empfangene Dateien | Die Bilder, Videos, Sprachnachrichten und Dateien, die Ihre ChatCube-Kontakte Ihnen gesendet haben | `direct/media`, **nicht verschlüsselt**, damit andere Programme sie öffnen können |
| Profilbilder | Ihres und die Ihrer Kontakte | `direct/pictures`, nicht verschlüsselt |
| Starteinstellungen | Ihr Anzeigename, der Name dieses Geräts, die Adresse des Relays, ob ein Anmeldecode verlangt wird | `direct/direct.json`, nicht verschlüsselt |
| Andere Messenger | Für jeden, den Sie verbinden: die Anmeldung (ein Passwort, Token oder Schlüssel) und was die Software dieses Messengers selbst speichert | Ein Ordner je Messenger; die Anmeldungen liegen in einem verschlüsselten Tresor, die Nachrichtendatenbank von Telegram ist verschlüsselt |
| ULTRA OS Cloud | Die Anmeldung bei Ihrem Cloud-Speicher, falls Sie ihn nutzen | `cloud/`, die Token in einem verschlüsselten Tresor |
| Zwischenspeicher | Kopien der letzten Chats und Ihre Entwürfe (verschlüsselt; es gibt keine, solange ein Passwort oder ein Authenticator Ihre ID schützt) sowie Dateien und Bilder, die von anderen Messengern geladen, eingefügt, aufgenommen oder zugeschnitten wurden | `cache/` |
| Vorlieben | Ihre Einstellungen und welche Chats Sie angeheftet, stummgeschaltet oder als ungelesen markiert haben | `settings.json` im Einstellungsordner (`~/.config/UltraCanvas/ChatCube`, `%APPDATA%\UltraCanvas\ChatCube`, `~/Library/Application Support/UltraCanvas/ChatCube`) |
| Übersetzungssprachen | Die Sprachmodelle, die Sie heruntergeladen haben (siehe 5.4) | Auf Ihrem Gerät, bis Sie sie in den Einstellungen entfernen |
| Protokolle | Das Protokoll der Telegram-Programmbibliothek, falls Sie Telegram nutzen; ein Protokoll von ChatCube selbst nur, wenn Sie es mit `--debug` oder `--log` starten | `telegram/tdlib.log`; die Datei, die Sie angeben |
| Absturzabbild (nur Windows) | Stürzt ChatCube ab, das Speicherabbild des Programms in diesem Moment, das Windows anlegt. Es kann Teile geöffneter Chats enthalten. Es bleibt auf Ihrem Gerät, solange Sie es nicht selbst jemandem senden | `%LOCALAPPDATA%\UltraCanvas\CrashDumps\` |

### 3.1 Wie diese Daten geschützt sind

Der Tresor ist eine verschlüsselte Datei (Schlüssel mit Argon2id abgeleitet,
Inhalt mit XChaCha20-Poly1305 verschlüsselt). Er lässt sich auf zwei Arten öffnen:

- **mit einem Passwort, das Sie wählen** (*Profil bearbeiten*). Ohne das Passwort
  kann niemand den Tresor öffnen, und niemand, auch wir nicht, kann es Ihnen
  zurückgeben; oder
- **ohne Passwort**, mit einer Schlüsseldatei daneben, die nur Ihr Benutzerkonto
  auf dem Gerät lesen kann. Wer den ganzen Datenordner lesen kann, kann dann auch
  den Tresor öffnen.

Ein Anmeldecode aus einer Authenticator-Anwendung hält andere auf Ihrem Gerät von
ChatCube fern; erst ein Passwort verschlüsselt Ihren Schlüssel gegen jemanden, der
die Dateien hat. Auf jedem Gerät, an das andere gelangen können, empfehlen wir ein
Passwort.

### 3.2 Wer diese Daten lesen kann

Sie und jeder, der Zugang zu Ihrem Benutzerkonto auf dem Gerät oder zu einer
Sicherung des Datenordners hat - mit gesetztem Passwort nur, wer auch dieses kennt,
abgesehen von den oben als nicht verschlüsselt genannten Dateien. Verknüpfen Sie
mehrere Geräte, werden Ihre Chats direkt und verschlüsselt zwischen ihnen kopiert;
sie laufen nicht über das Relay.

Löschen Sie einen Chat, verschwindet er von Ihrem Gerät; Ihr Kontakt behält seine
Kopie. *Für alle löschen* bittet auch die anderen Geräte, eine Nachricht zu
löschen. Eine Kopie, die jemand woanders gespeichert hat, oder ein Gerät, das sich
nie wieder verbindet, erreicht das nicht.

### 3.3 Unsere Rolle

Was auf Ihrem Gerät geschieht, geschieht unter Ihrer Kontrolle und für Ihre eigenen
Zwecke. Dafür ist die ULTRA OS Development GmbH **nicht Verantwortlicher** im Sinne
von Art. 4 Nr. 7 DSGVO; wir beschreiben es der Transparenz halber. Für das, was
unser Relay erreicht, **sind wir der Verantwortliche**; davon handelt Abschnitt 4.

## 4. Was unser Relay erhält und speichert

Das Relay tut, was zwei Geräte über das Internet nicht füreinander tun können: Es
sagt, wem eine ChatCube ID gehört und ob Ihre Kontakte online sind, stellt direkte
Verbindungen und Anrufe her und bewahrt eine Nachricht für jemanden auf, der gerade
nicht erreichbar ist.

ChatCube nutzt unser Relay, wenn Sie nicht unter *Einstellungen > Netzwerke > Relay*
ein anderes oder keines eintragen, bevor Ihre ID erstellt wird. Ohne Relay arbeitet
ChatCube nur in Ihrem lokalen Netzwerk, und nichts in diesem Abschnitt gilt.

### 4.1 Ihr Konto

| Daten | Wozu das Relay sie hat | Wie lange |
|---|---|---|
| Ihre ChatCube ID, der öffentliche Schlüssel, aus dem sie gebildet ist, und wann sie erstellt wurde | Sie kennzeichnen Sie; die Signatur des Schlüssels meldet Sie anstelle eines Passworts an | Solange Ihre ID besteht |
| Anzeigename | Wird Personen gezeigt, denen Sie schreiben, und Mitgliedern Ihrer Gruppen. Er muss nicht Ihr richtiger Name sein | Solange Ihre ID besteht; Sie können ihn ändern |
| E-Mail-Adresse, und ob sie bestätigt ist | Um sie zu bestätigen, Ihre ID wiederherzustellen und Sie über Wiederherstellungen und abgemeldete Geräte zu informieren. Niemand anderem wird sie gezeigt | Bis Sie sie ändern oder Ihre ID gelöscht wird |
| Telefonnummer, und ob sie bestätigt ist | ChatCube fragt danach, wenn Sie eine ID erstellen, als zweiten Weg, Sie wegen Ihres Kontos zu erreichen. Derzeit bestätigt das Relay sie nur mit einem Code; die Wiederherstellung selbst läuft über E-Mail. Niemand anderem wird sie gezeigt | Bis Sie sie ändern oder Ihre ID gelöscht wird |
| Ihre Geräte: für jedes ein Schlüssel und eine Kennung, wann es hinzugefügt oder entfernt wurde, der Name, den Sie ihm gegeben haben, wann es zuletzt verbunden war und ob und von welchem Gerät es abgemeldet wurde | Damit Nachrichten alle Ihre Geräte erreichen und Sie diese verwalten können. Namen und Zeiten werden nur Ihnen gezeigt | Die signierte Geräteliste bleibt, solange Ihre ID besteht, einschließlich entfernter Geräte |
| Anmeldungen | Ein Fingerabdruck (Hash) des Tokens jedes angemeldeten Geräts | 30 Tage oder bis zur Abmeldung |
| Öffentliche Schlüssel für neue Unterhaltungen | Andere brauchen sie, um Ihnen eine verschlüsselte erste Nachricht zu senden, während Sie nicht erreichbar sind | Bis sie ersetzt werden (wöchentlich) oder das Gerät entfernt wird |
| Welcher Fassung der Nutzungsbedingungen Sie wann zugestimmt haben | Um zu wissen, was vereinbart ist, und Sie nach einer neueren Fassung zu fragen | Solange Ihre ID besteht |
| Ob wir Ihre ID gesperrt haben, seit wann und warum | Um die Sperre durchzuführen und Ihnen den Grund zu nennen (Nutzungsbedingungen, Abschnitt 8) | Bis wir die Sperre aufheben oder Ihre ID gelöscht wird |
| Wann Sie zuletzt online waren | Wird den Kontakten gezeigt, die Sie angenommen haben, und Mitgliedern gemeinsamer privater Gruppen | Wird jedes Mal ersetzt, wenn Sie online sind. Unter *Einstellungen > Nachrichten > Zuletzt online* ausgeschaltet, wird es gelöscht und nicht mehr für andere aufbewahrt; die Zeit in Ihrer eigenen Geräteliste bleibt |

### 4.2 Ihre Kontakte, Gruppen und Nachrichten

| Daten | Wozu das Relay sie hat | Wie lange |
|---|---|---|
| Ihre Kontakte: wen Sie hinzugefügt haben, wer Sie angefragt hat, wer angenommen hat, und wann | Um Ihnen zu zeigen, wer da ist, und Fremde zurückzuhalten, bis Sie sie annehmen | Bis Sie den Kontakt entfernen oder Ihre ID gelöscht wird |
| Wen Sie blockiert haben | Damit nichts von dieser Person Sie erreicht. Sie erfährt es nicht | Bis Sie die Blockierung aufheben |
| Gruppen: Name, Beschreibung, Eigentümer, Mitglieder, ob die Gruppe öffentlich ist, wen ihr Eigentümer gesperrt hat, und die signierte Liste, wer beigetreten ist, hinzugefügt wurde oder gegangen ist | Um Nachrichten an die Mitglieder zuzustellen und zu zeigen, dass niemand heimlich hinzugefügt wurde. **Gruppennamen und -beschreibungen sind nicht verschlüsselt** | Derzeit ohne zeitliche Grenze, auch nachdem das letzte Mitglied gegangen ist [entscheiden: wann eine leere Gruppe gelöscht wird]; eine Gruppe, die leer ist, weil ihr letztes Mitglied seine ID gelöscht hat, wird mit dieser ID gelöscht; was bleibt, nachdem Sie gegangen sind, steht in 7.2 |
| Nachrichten, die nicht sofort zugestellt werden können, und Nachrichten an Gruppen: der verschlüsselte Inhalt, der Absender, das empfangende Gerät, die Unterhaltung oder Gruppe, eine Nachrichtennummer und die Zeit | Um sie zuzustellen. Der Inhalt ist **Ende-zu-Ende-verschlüsselt; wir können ihn nicht lesen**. Dazu gehören Dateien bis 64 MB, die in verschlüsselten Teilen gesendet werden | Bis Ihr Gerät sie abgeholt hat, höchstens 30 Tage |
| Signale für Anrufe und direkte Verbindungen (4.4) und „schreibt gerade“ | Werden an die andere Person weitergegeben | Nicht gespeichert |
| Zähler gegen Missbrauch: wie oft Sie Personen geschrieben haben, die Sie nicht angenommen haben, und wie viele Links oder Codes angefordert wurden, je ID, E-Mail-Adresse oder Netzwerkadresse | Um Spam und Angriffe zu begrenzen | 24 Stunden |

Sind beide online, laufen Nachrichten zwischen zwei Personen in der Regel direkt
zwischen ihren Geräten und nicht über das Relay.

### 4.3 Kontowiederherstellung und Abmelden eines Geräts

- **Die Wiederherstellung** (*Profil bearbeiten > Diese ID zurückholen*) ist
  **ausgeschaltet, bis Sie sie einschalten**. Das Relay bewahrt dann eine Kopie des
  Schlüssels Ihrer ChatCube ID auf, verschlüsselt mit einem Schlüssel von uns.
  **Für diese Kopie haben wir die Mittel, sie zu entschlüsseln**; wer Ihren
  Schlüssel hat, kann in Ihrem Namen handeln. Wir verwenden sie nur, um Ihnen Ihre
  ID zurückzugeben, nachdem Sie über den Link bestätigt haben, der an Ihre
  E-Mail-Adresse geht. Schalten Sie die Wiederherstellung aus, wird die Kopie
  gelöscht.
- **Eine laufende Wiederherstellung** wird 30 Minuten aufbewahrt: für welche ID sie
  ist und von welcher Netzwerkadresse sie begonnen wurde. Links werden nur als
  Fingerabdruck gespeichert und gelöscht, sobald sie benutzt oder abgelaufen sind.
- **Ein Authenticator zum Abmelden von Geräten**: Hinterlegen Sie einen, bewahrt das
  Relay sein Geheimnis auf, verschlüsselt mit demselben Schlüssel von uns, weil es
  die Codes prüfen muss. Sie können ihn jederzeit entfernen.

### 4.4 Anrufe und direkte Verbindungen

Für einen Anruf, eine direkte Nachricht oder eine Datei versuchen die beiden Geräte,
sich direkt miteinander zu verbinden. Dazu tauschen sie über das Relay ihre
Netzwerkadressen aus. Das bedeutet:

- **Personen, die Sie als Kontakt angenommen haben, können Ihre IP-Adresse
  erfahren**, und Sie deren. Aus einer IP-Adresse lassen sich ein ungefährer Ort
  und der Internetanbieter ableiten. Wen Sie nicht angenommen haben, der kann eine
  solche Verbindung nicht beginnen.
- Um seine eigene Adresse zu erfahren, fragt ein Gerät unseren STUN-Server; gibt es
  keinen direkten Weg, läuft der verschlüsselte Anruf über unseren TURN-Server
  ([Name des Servers]). Dieser Server sieht die IP-Adressen beider Seiten, die Zeit
  und die Datenmenge, aber nicht den Inhalt, und er speichert [nichts - die
  Protokollierung des Servers bestätigen].

### 4.5 Verbindungsprotokolle

Wie jeder Server schreiben das Relay und der Webserver davor ein Protokoll: Ihre
IP-Adresse, die Zeit und die Adresse der Anfrage. Diese Adresse kann eine ChatCube ID
enthalten (etwa die, nach der Sie gesucht haben), die Nummer einer Gruppe oder den
Einmalcode eines Links, den wir Ihnen gemailt haben. Das Protokoll vermerkt außerdem
fehlgeschlagene E-Mails und SMS, wobei Adresse oder Nummer unkenntlich gemacht sind.
Nachrichteninhalte enthält es nie. **Zweck:** den Dienst sicher zu betreiben und
Fehler zu finden. **Aufbewahrt für:** [eine kurze Frist - die Einstellung des Servers
bestätigen; Verkehrsdaten sind grundsätzlich zu löschen, sobald die Verbindung
beendet ist, § 9 TDDDG].

### 4.6 E-Mails und SMS

Wir senden Ihnen nur Nachrichten zu Ihrem Konto: den Link, der Ihre Adresse
bestätigt, Links zur Wiederherstellung, Links zum Abmelden eines Geräts oder zum
Löschen Ihrer ID, Hinweise, dass eines davon geschehen ist, was wir über eine Meldung
von Ihnen entschieden haben, den Grund, wenn wir Ihre ID sperren oder Ihre Gruppe
schließen, und per SMS den Code, der Ihre Telefonnummer bestätigt. Newsletter oder Werbung senden wir auf diesem Weg nicht.

### 4.7 Wer was sehen kann

| Wer | Was |
|---|---|
| Jeder, der Ihre ChatCube ID hat und am Relay angemeldet ist | Ihren Anzeigenamen, Ihren öffentlichen Schlüssel und den Schlüssel Ihres Hauptgeräts. Diese Person kann Ihnen eine Anfrage senden |
| Wen Sie angenommen haben | Außerdem, ob Sie online sind, wann Sie es zuletzt waren (wenn nicht ausgeschaltet), Ihr Profilbild, Ihre Geräteliste ohne die Namen und Ihre IP-Adresse, wenn eine direkte Verbindung entsteht |
| Mitglieder einer gemeinsamen privaten Gruppe | Ihren Anzeigenamen, ob Sie online sind und wann Sie es zuletzt waren, Ihre Geräteliste |
| Jeder, der am Relay angemeldet ist | Bei einer **öffentlichen Gruppe**: Name, Beschreibung, Eigentümer, Zahl der Mitglieder und die signierte Liste der Mitglieder. **Treten Sie einer öffentlichen Gruppe bei, können andere sehen, dass Sie darin sind.** Ihre Mitglieder sehen außerdem Ihren Anzeigenamen und Ihre Geräteliste |
| Wir | Was dieser Abschnitt 4 aufzählt - nicht den Inhalt Ihrer Nachrichten, Dateien oder Anrufe, außer dem Text von Nachrichten, die uns jemand meldet (4.8) |

Ihr Profilbild wird Ihren Kontakten Ende-zu-Ende-verschlüsselt gesendet. Das Relay
hat es nicht.

### 4.8 Zwecke und Rechtsgrundlagen

- **Bereitstellung von ChatCube** (4.1 bis 4.4 und 4.6): der Vertrag mit Ihnen, die
  Nutzungsbedingungen (Art. 6 Abs. 1 lit. b DSGVO). Die Wiederherstellung und ein
  Authenticator für Abmeldungen gehören nur dazu, wenn Sie sie einschalten.
- **Sicherheit, Fehlersuche und Grenzen gegen Spam und Angriffe** (Zähler in 4.2,
  Protokolle in 4.5): unser berechtigtes Interesse an einem Dienst, der funktioniert
  und nicht missbraucht wird (Art. 6 Abs. 1 lit. f DSGVO).
- **Bearbeitung von Meldungen rechtswidriger Inhalte oder von Missbrauch**
  (Nutzungsbedingungen, Abschnitt 8): wer wen oder welche Gruppe wann und aus
  welchem Grund gemeldet hat, was die meldende Person dazu schreibt, **Text,
  Absender und Zeit der Nachrichten, die sie mitsenden möchte** - nie Bilder oder
  Dateien -, und unsere Entscheidung. Eine Nachricht von Ihnen kann uns also
  erreichen, wenn jemand, der sie erhalten hat, sie meldet. Rechtsgrundlage: unsere
  rechtlichen Verpflichtungen und unser berechtigtes Interesse, Missbrauch zu
  beenden (Art. 6 Abs. 1 lit. c und f DSGVO). Aufbewahrt bis zu unserer
  Entscheidung und 180 Tage danach [Frist bestätigen]; Meldungen per E-Mail für
  [Zeitraum].
- **Rechtliche Verpflichtungen**, etwa eine rechtmäßige Anordnung einer Behörde oder
  eines Gerichts (Art. 6 Abs. 1 lit. c DSGVO). Herausgeben können wir nur, was wir
  haben; den Inhalt Ihrer Nachrichten haben wir nicht.
- ChatCube ist ein Telekommunikationsdienst. Das Fernmeldegeheimnis (§ 3 TDDDG) und
  die Regeln für Verkehrsdaten (§§ 9 ff. TDDDG) gelten zusätzlich [in der
  rechtlichen Prüfung bestätigen].

Um in der Anwendung eine ID auf unserem Relay zu erstellen, müssen Sie einen Namen,
eine E-Mail-Adresse und eine Telefonnummer angeben. Gesetzlich verpflichtet sind Sie
dazu nicht; ohne sie können Sie ChatCube nicht mit unserem Relay nutzen.

Es gibt keine automatisierte Entscheidungsfindung und kein Profiling (Art. 22
DSGVO).

### 4.9 Wer für uns Daten verarbeitet, und wo

| Leistung | Auftragsverarbeiter | Ort |
|---|---|---|
| Betrieb des Servers für Relay, STUN und TURN | [Name, Anschrift] | [Deutschland / EU] |
| Versand von E-Mails | [Name, Anschrift] | [EU] |
| Versand von SMS (Ihre Telefonnummer und der Code) | [BudgetSMS - Name, Anschrift] | [Land; bei einem Land außerhalb der EU die Garantie] |

Sie handeln nach unserer Weisung auf Grundlage eines Vertrags (Art. 28 DSGVO). An
niemanden sonst geben wir Ihre Daten weiter, es sei denn, das Gesetz verpflichtet uns
dazu.

Vor jeder Aktualisierung der Relay-Software legen wir eine Kopie seiner Datenbank an
und bewahren die letzten fünf dieser Kopien auf [und weitere Sicherungen: …].
Gelöschte Daten können darin enthalten bleiben, bis die Kopien ersetzt sind,
spätestens nach [Zeitraum].

### 4.10 Das Relay eines anderen Betreibers

Tragen Sie in den Einstellungen ein anderes Relay ein, erhält dessen Betreiber die in
diesem Abschnitt beschriebenen Daten und ist dafür der Verantwortliche. Wir erhalten
davon nichts.

## 5. Andere Server, die ChatCube kontaktiert, und warum

### 5.1 Andere Messenger, die Sie verbinden

ChatCube kann die Chats anderer Messenger neben den eigenen zeigen. Es verbindet sich
von Ihrem Gerät aus direkt mit dem Messenger, mit Ihrem Konto dort. **Weder die Chats
noch Ihre Anmeldung laufen über unsere Server.**

| Messenger | Wer Ihre Daten erhält | Womit Sie sich anmelden |
|---|---|---|
| Telegram | Telegram (der Betreiber, den Telegram in seiner eigenen Datenschutzerklärung nennt) | Ihre Telefonnummer und ein Code, oder ein QR-Code |
| Matrix | Der Betreiber Ihres Homeservers und die Server der Personen, denen Sie schreiben | Benutzername und Passwort |
| Mastodon | Der Betreiber Ihres Servers und die Server der Personen, denen Sie schreiben | Die Seite des Servers in Ihrem Browser |
| Mattermost, Zulip | Der Betreiber des Servers, den Sie eintragen | Benutzername oder E-Mail-Adresse und Passwort |
| Signal | Signal Messenger LLC, über das Programm signal-cli auf Ihrem Computer | Ein QR-Code, den Sie mit Ihrem Telefon scannen |
| XMPP | Der Betreiber Ihres Servers und die Server der Personen, denen Sie schreiben | Adresse und Passwort |
| IRC | Der Betreiber des Netzwerks, das Sie eintragen, und alle im Kanal | Spitzname und ein Passwort, falls er registriert ist |

Jeder erhält Ihre Nachrichten, die üblichen Kontodaten und Ihre IP-Adresse und ist
dafür nach seiner eigenen Datenschutzerklärung der Verantwortliche. Nur Signal und
verschlüsselte Matrix-Räume sind in ChatCube Ende-zu-Ende-verschlüsselt; bei den
anderen kann der Betreiber Ihre Nachrichten lesen. Telegram erfährt außerdem die Art
des Geräts und die Version von ChatCube, so wie bei seinen eigenen Anwendungen.

Für die Anmeldung bei Telegram fragt ChatCube unser Relay nach der Kennung der
Anwendung (nicht Ihrer Person), die Telegram verlangt. Das Relay erfährt dadurch,
dass Ihre ID danach gefragt hat, und nichts über Ihr Telegram-Konto.

**Rechtsgrundlage:** Sie verlangen dies, indem Sie den Messenger verbinden (Art. 6
Abs. 1 lit. b DSGVO). **Einstellung:** Jeder Messenger wird einzeln verbunden und
abgemeldet; zu Beginn ist keiner verbunden.

### 5.2 Karten und Orte (OpenStreetMap)

- **Eine Nachricht mit einem Ort zeigt eine kleine Karte.** Um sie zu zeichnen, lädt
  ChatCube Kartenbilder von `tile.openstreetmap.org`, **sobald die Nachricht auf
  Ihrem Bildschirm ist, auch wenn jemand anderes sie gesendet hat**. Der Server
  erfährt Ihre IP-Adresse und welchen Ausschnitt der Karte Sie ansehen - bei einem
  geteilten Ort also ungefähr diesen Ort.
- **Standort einfügen** sendet, was Sie in die Suche eingeben, oder den Punkt, den
  Sie auf der Karte anklicken, an `nominatim.openstreetmap.org`, zusammen mit der
  Sprache der Anwendung.
- **Meine Position** fragt Ihr Betriebssystem nach Ihrer Position, nur wenn Sie
  darauf klicken. Das System kann dafür eigene Dienste nutzen (es gelten seine
  Einstellungen und seine Datenschutzerklärung) und Sie vorher fragen. ChatCube
  sucht dann beim selben OpenStreetMap-Server die Adresse zu der Position und setzt
  sie in die Nachricht ein; niemand erhält sie, bevor Sie die Nachricht senden.

**Empfänger:** die OpenStreetMap Foundation, Vereinigtes Königreich, für das die
Europäische Kommission ein angemessenes Datenschutzniveau festgestellt hat
[bestätigen, dass der Beschluss in Kraft ist]. **Rechtsgrundlage:** Art. 6 Abs. 1
lit. b DSGVO für die Funktionen, die Sie nutzen; Art. 6 Abs. 1 lit. f DSGVO für die
Anzeige einer Karte, die Ihnen gesendet wurde. **Einstellung:** Für die Karten in
Nachrichten gibt es derzeit keine.

### 5.3 Große Dateien (ULTRA OS Cloud)

Eine Datei über 64 MB läuft über die ULTRA OS Cloud, wenn Sie sich unter
*Einstellungen > Netzwerke > Cloud-Speicher* dort angemeldet haben. ChatCube
verschlüsselt die Datei zuerst auf Ihrem Gerät. Der Speicher erhält verschlüsselte
Daten unter einem zufälligen Namen, Ihr Konto, die ungefähre Größe und die Zeit; der
Schlüssel reist nur in der verschlüsselten Nachricht. Ruft Ihr Kontakt die Datei ab,
erfährt der Speicher dessen IP-Adresse; ein Konto braucht er nicht.

Die Datei bleibt in Ihrem Speicher, bis Sie ihre Nachricht für alle löschen, oder so
lange, wie Sie es dort eingestellt haben. **Empfänger:** die ULTRA OS Development GmbH
als Betreiberin Ihres ULTRA-OS-Kontos und, für die verschlüsselten Dateien, der
Anbieter des Speichers dahinter, mit dem sich die Geräte direkt verbinden
[Cloudflare, Inc., USA (R2) - Anbieter, Region und Garantie für die USA bestätigen].
Was das Konto speichert und was geschieht, wenn Sie einen Speichertarif kaufen
(Bestellung, Zahlung, Rechnung), steht in der Erklärung dieses Dienstes [Link].
**Rechtsgrundlage:** Art. 6 Abs. 1 lit. b DSGVO. **Einstellung:** *Einstellungen >
Netzwerke > Cloud-Speicher*.

### 5.4 Übersetzen von Nachrichten

Das Übersetzen ist **ausgeschaltet, bis Sie es einschalten** (*Einstellungen >
Verhalten > Übersetzung*). Nachrichten werden **auf Ihrem Gerät** übersetzt; ihr Text
wird niemandem gesendet. Eine Sprache muss ChatCube einmal herunterladen, nachdem es
Sie gefragt hat, von `github.com` (GitHub, Inc., USA) oder, wenn das nicht gelingt,
von `huggingface.co` (Hugging Face, Inc., USA). Der Server erfährt Ihre IP-Adresse
und welche Sprachdatei verlangt wurde. **Rechtsgrundlage:** Ihre Einwilligung, wenn
ChatCube fragt (Art. 6 Abs. 1 lit. a DSGVO). [Übermittlung in die USA: die Garantie
bestätigen, zum Beispiel das EU-U.S. Data Privacy Framework.]

### 5.5 Ihr lokales Netzwerk

Setzen Sie das Häkchen bei *Auch Personen in diesem Netzwerk finden* oder nutzen Sie
ChatCube ohne Relay, gibt Ihr Gerät im lokalen Netzwerk Ihre **ChatCube ID, eine
Kennung des Geräts und Ihren Anzeigenamen** bekannt, damit andere ChatCubes dort Sie
finden. **Jeder in diesem Netzwerk kann das sehen** - denken Sie daran im Hotel oder
im Café. Es verlässt das lokale Netzwerk nicht. **Einstellung:** ausgeschaltet, wenn
Sie das Häkchen nicht beim Erstellen Ihrer ID oder beim Verknüpfen eines Geräts
setzen; später lässt es sich derzeit in keiner Einstellung ändern.

### 5.6 Links, die Sie anklicken

Ein Link in einer Nachricht öffnet sich in Ihrem Webbrowser, und ab dann gelten die
Datenschutzerklärungen des Browsers und der Website. Vorschauen von Links lädt
ChatCube nicht von selbst.

### 5.7 Benachrichtigungen

Neue Nachrichten und Anrufe werden über die Benachrichtigungen Ihres Betriebssystems
angezeigt, mit dem Absender und dem Anfang der Nachricht. Je nach Einstellung zeigt
das System sie auch auf einem gesperrten Bildschirm. ChatCube nutzt derzeit **keinen
Push-Dienst** von Apple oder Google. **Einstellung:** *Einstellungen > Nachrichten >
Neue Nachrichten* und *Einstellungen > Anrufe und Töne > Eingehende Anrufe*.

### 5.8 Mikrofon, Kamera und Bildschirm

ChatCube nutzt das Mikrofon, die Kamera oder Ihren Bildschirm nur für das, was Sie
beginnen: einen Anruf, eine Sprach- oder Videonachricht, ein Bildschirmfoto, das
Teilen Ihres Bildschirms oder einen Test in den Einstellungen. Die andere Person sieht
alles in dem Teil des Bildschirms, den Sie teilen.

### 5.9 Ein Proxy

Stellen Sie unter *Einstellungen > Netzwerke > Proxy* einen Proxy ein, laufen die
Verbindungen darüber. Sein Betreiber sieht, mit welchen Servern Sie sich wann
verbinden, nicht den verschlüsselten Inhalt.

### 5.10 App-Stores

Installieren Sie ChatCube aus einem App-Store, wickelt dessen Betreiber den Download
und die Aktualisierungen nach seiner eigenen Datenschutzerklärung ab und erhebt je
nach den Einstellungen Ihres Systems Diagnosedaten. Wir erhalten die Statistiken, die
der Store jedem Anbieter gibt; Sie können wir daraus nicht erkennen.

## 6. Was wir nicht tun

Wir:

- lesen Ihre Nachrichten, Dateien oder Anrufe nicht und durchsuchen sie auch nicht auf
  Ihrem Gerät;
- zeigen keine Werbung und setzen keine Werbe- oder Tracking-Software Dritter ein;
- erheben keine Nutzungsstatistiken, Absturzberichte oder Telemetrie;
- lesen nicht das Adressbuch Ihres Geräts;
- verkaufen Ihre Daten nicht und trainieren damit keine künstliche Intelligenz;
- erstellen keine Profile über Sie.

## 7. Ihre Rechte

Nach der DSGVO haben Sie das Recht auf Auskunft (Art. 15), Berichtigung (Art. 16),
Löschung (Art. 17), Einschränkung der Verarbeitung (Art. 18) und Datenübertragbarkeit
(Art. 20). Eine Einwilligung können Sie jederzeit mit Wirkung für die Zukunft
widerrufen (Art. 7 Abs. 3).

**Widerspruchsrecht (Art. 21 DSGVO): Soweit wir Daten auf Grundlage unserer
berechtigten Interessen verarbeiten, können Sie aus Gründen, die sich aus Ihrer
besonderen Situation ergeben, jederzeit widersprechen.**

### 7.1 Wie Sie sie ausüben

- **Auf Ihrem Gerät** sehen, berichtigen und löschen Sie Ihre Daten selbst.
- **Auf dem Relay** können Sie Name, E-Mail-Adresse und Telefonnummer unter *Profil
  bearbeiten* ändern, Kontakte entfernen, Gruppen verlassen, Geräte entfernen, die
  Wiederherstellung und *Zuletzt online* ausschalten und Ihre ID löschen (7.2).
- Für alles andere schreiben Sie an [privacy@ultraos.eu], möglichst von der
  bestätigten E-Mail-Adresse Ihrer ID, und nennen Sie uns Ihre ChatCube ID. Wir müssen
  sicher sein, dass die ID Ihnen gehört, und bitten Sie gegebenenfalls, das zu
  bestätigen. Wir antworten innerhalb eines Monats.

### 7.2 Löschen Ihrer ChatCube ID

Sie können sie jederzeit selbst löschen:

- in ChatCube auf Ihrem Hauptgerät: *Einstellungen > Extras > Meine ID löschen*;
  oder
- ohne die Anwendung unter <https://relay-chatcube.ultraos.eu/delete-id>: Wir senden
  einen Link an die bestätigte E-Mail-Adresse Ihrer ID.

Ist beides nicht möglich, schreiben Sie uns wie oben beschrieben. Wenn Sie ChatCube
nur von Ihrem Gerät entfernen, wird Ihre ID auf dem Relay nicht gelöscht.

**Auf dem Relay sofort gelöscht** werden Ihr Name, öffentlicher Schlüssel, E-Mail-
Adresse, Telefonnummer, Kontakte, Blockierliste, Geräte, Anmeldungen, die Kopie für
die Wiederherstellung, Ihre Mitgliedschaft in Gruppen, die Nachrichten, die auf Sie
warten, und Ihre noch nicht zugestellten. **Auf Ihren Geräten** löscht ChatCube Ihren
Schlüssel, Ihre Kontakte und Ihre ChatCube-Chats, sobald das jeweilige Gerät online
ist; haben Sie den Link in der E-Mail benutzt, sagt es Ihnen jedes Gerät, und Sie
löschen sie dort mit einer Schaltfläche. Dateien, die Sie anderswo gespeichert haben,
die anderen verbundenen Messenger und Ihr ULTRA-OS-Konto bleiben.

**Was bleibt:**

- was Sie vorher gesendet haben, auf den Geräten der Personen, die es erhalten haben;
- die Nummer der gelöschten ID, wann sie gelöscht wurde und die Signatur ihres
  Schlüssels dafür, ohne zeitliche Grenze: So kann niemand die ID übernehmen, und Ihre
  anderen Geräte können prüfen, dass sie wirklich gelöscht wurde;
- die Nummer Ihrer ID als Eigentümer einer Gruppe, die noch andere Mitglieder hat;
- Meldungen über Sie, solange Abschnitt 4.8 es sagt. In Meldungen, die Sie abgegeben
  haben, wird Ihre ID entfernt.

Die signierten Mitgliederlisten der Gruppen, in denen Sie waren, behalten die
Einträge, die Ihre ID nennen (eine Nummer ohne Ihren Namen), solange das Relay die
Gruppe aufbewahrt: Jeder Eintrag baut auf dem vorigen auf, und die Mitglieder prüfen
damit, dass niemand heimlich hinzugefügt wurde [in der rechtlichen Prüfung
bestätigen].

IDs, die nicht mehr genutzt werden, löschen wir nicht von uns aus [entscheiden: eine
Frist, nach der ungenutzte IDs gelöscht werden].

### 7.3 Beschwerden

Sie können sich bei einer Aufsichtsbehörde beschweren (Art. 77 DSGVO), zum Beispiel an
Ihrem Wohnort. Für ChatCube als Telekommunikationsdienst ist das nach unserer
Auffassung die oder der Bundesbeauftragte für den Datenschutz und die
Informationsfreiheit (§ 29 TDDDG), Graurheindorfer Straße 153, 53117 Bonn; für unsere übrige
Verarbeitung die oder der Landesbeauftragte für Datenschutz und Informationsfreiheit
Nordrhein-Westfalen, Kavalleriestraße 2–4, 40213 Düsseldorf [die Aufteilung in der
rechtlichen Prüfung bestätigen].

## 8. Kinder

ChatCube richtet sich nicht an Kinder. Nach den Nutzungsbedingungen müssen Sie
mindestens [16] Jahre alt sein, um eine ChatCube ID zu erstellen. Wir prüfen das nicht;
erfahren wir, dass ein jüngeres Kind eine ID auf unserem Relay nutzt, löschen wir sie.

## 9. Änderungen dieser Erklärung

Wir passen diese Erklärung an, wenn sich die Datenflüsse von ChatCube oder seinem Relay
ändern. Version und Datum am Anfang kennzeichnen den aktuellen Text; frühere Fassungen
sind im Quellcode-Archiv des Projekts verfügbar. Über Änderungen, die für Sie wichtig
sind, informieren wir Sie in der Anwendung, zusammen mit den Nutzungsbedingungen.
