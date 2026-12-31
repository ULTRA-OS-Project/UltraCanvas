# Nutzungsbedingungen — ChatCube

**Version 0.2 (Entwurf zur rechtlichen Prüfung) · 30. Dezember 2026**

Diese Bedingungen gelten zwischen Ihnen und der **ULTRA OS Development GmbH**
(„wir“), wenn Sie den Messenger **ChatCube** nutzen. Sie werden unter
www.ultraos.eu veröffentlicht. Was mit Ihren Daten geschieht, steht in der
Datenschutzerklärung daneben.

> **Prüfstatus.** Dieser Text wurde aus dem Quellcode und der Dokumentation von
> ChatCube 0.1.96 und seinem Relay 1.18.0 erstellt. Die Angaben in eckigen
> Klammern (`[…]`) sind auszufüllen oder zu entscheiden, und der gesamte Text
> ist vor der Veröffentlichung anwaltlich zu prüfen. Die offenen Fragen und
> was noch fehlt, bevor diese Bedingungen in Kraft treten können, stehen im
> Projektarchiv (Docs/Legal/Terms/README.md).

**Das Wichtigste in Kürze** (als Lesehilfe; maßgeblich sind die Abschnitte
darunter):

- ChatCube ist kostenlos. Nur mehr Speicher für große Dateien kostet Geld,
  wenn Sie ihn möchten (Abschnitt 6).
- Ihre Nachrichten sind Ende-zu-Ende-verschlüsselt. Wir können sie nicht lesen,
  und wir können Ihnen einen verlorenen Schlüssel oder ein vergessenes Passwort
  nicht zurückgeben.
- Sie müssen mindestens [16] Jahre alt sein und dürfen ChatCube nicht nutzen,
  um anderen zu schaden. Missbrauch dulden wir nicht, und Meldungen gehen wir
  nach.
- Notrufe sind mit ChatCube nicht möglich.
- Sie können jederzeit aufhören.

## 1. Wofür diese Bedingungen gelten

1.1 Sie gelten für die **Anwendung ChatCube** und für das **ChatCube-Relay**
unter `relay-chatcube.ultraos.eu`, den Server, den wir dafür betreiben. Das
Relay registriert Ihre ChatCube ID, stellt Verbindungen und Anrufe her und
bewahrt Nachrichten für Personen auf, die gerade nicht erreichbar sind.

1.2 Sie gelten nicht für:

- **andere Messenger**, die Sie mit ChatCube verbinden, etwa Telegram, Matrix
  oder Signal (Abschnitt 9);
- **Relays, die andere betreiben.** Tragen Sie ein solches in den Einstellungen
  ein, gelten dafür die Regeln seines Betreibers;
- Ihr **ULTRA-OS-Konto und die ULTRA OS Cloud**, für die eigene Bedingungen
  gelten [Link]. Was sie für ChatCube bedeuten, steht in Abschnitt 6.

1.3 Die Software von ChatCube und des Relays ist **quelloffen** (MIT-Lizenz).
Diese Lizenz gibt Ihnen das Recht, die Software zu nutzen, zu ändern und
weiterzugeben; diese Bedingungen nehmen Ihnen davon nichts. Sie regeln den
Dienst, den wir betreiben, und wie Sie ihn nutzen.

## 2. Wie der Vertrag zustande kommt

2.1 Der Vertrag über die Nutzung des Relays kommt zustande, wenn Sie diesen
Bedingungen zustimmen und mit *Meine ChatCube ID erstellen* eine ChatCube ID
auf unserem Relay anlegen. Die Anwendung zeigt Ihnen vorher diese Bedingungen und
die Datenschutzerklärung und lässt Sie die wichtigsten Regeln aus Abschnitt 7
einzeln bestätigen. Das Relay bewahrt auf, welcher Fassung Sie wann zugestimmt
haben.

2.2 Nutzen Sie ChatCube ohne unser Relay, kommt kein Vertrag über das Relay
zustande. Die Abschnitte 5, 7, 9, 13 und 14 gelten dann, soweit sie die
Anwendung betreffen.

2.3 Der Vertrag kann auf Deutsch oder Englisch geschlossen werden. Wir speichern
den Vertragstext nicht für Sie persönlich. Sie können diese Bedingungen jederzeit
in der Anwendung lesen (*Einstellungen > Extras > Über*) und, auch in früheren
Fassungen, unter [Adresse] lesen und speichern.

## 3. Wer ChatCube nutzen darf

3.1 Sie müssen mindestens **[16] Jahre** alt sein. Sind Sie noch nicht
volljährig, müssen Ihre Eltern oder sonstigen gesetzlichen Vertreter diesen
Bedingungen zustimmen.

3.2 Geben Sie eine E-Mail-Adresse und eine Telefonnummer an, die Ihnen gehören.
Ihr Anzeigename muss nicht Ihr richtiger Name sein, darf andere aber nicht
glauben machen, Sie seien jemand anderes.

3.3 Wir können eine neue ID ablehnen, wenn wir die Nutzung derselben Person
schon einmal aus wichtigem Grund beendet haben (Abschnitt 8.5).

## 4. Was ChatCube bietet

4.1 Mit einer ChatCube ID können Sie mit anderen Nachrichten, Bilder und Dateien
austauschen, in Gruppen schreiben und Sprach- und Videoanrufe führen.
Nachrichten, Dateien und Anrufe zwischen ChatCube-Nutzern sind
Ende-zu-Ende-verschlüsselt.

4.2 Die Anwendung und das Relay sind **kostenlos**. Wir zeigen keine Werbung.

4.3 Damit der Dienst für alle funktioniert, gibt es Grenzen. Derzeit sind das:

| | |
|---|---|
| Eine Nachricht wartet auf dem Relay auf ein Gerät, das nicht erreichbar ist | bis zu 30 Tage, danach wird sie gelöscht |
| Dateien, die ChatCube selbst überträgt | bis zu 64 MB je Datei; größere: Abschnitt 6 |
| Mitglieder einer privaten / einer öffentlichen Gruppe | bis zu 64 / 256 |
| Mit einer ID verknüpfte Geräte neben dem Hauptgerät | bis zu 5 |
| Nachrichten an jemanden, der Sie noch nicht angenommen hat | bis zu 30 am Tag, an höchstens 50 solche Personen am Tag |

Diese Grenzen können wir nach Abschnitt 11 ändern.

4.4 Was Sie wissen sollten, bevor Sie sich auf ChatCube verlassen:

- **Keine Notrufe.** ChatCube ist kein Telefondienst. Sie erreichen damit weder
  112 noch 110 noch eine andere Notrufnummer.
- **Auf Telefonen und Tablets kommen Nachrichten und Anrufe nur an, solange
  ChatCube geöffnet ist**, weil es noch keinen Push-Dienst nutzt.
- Anrufe brauchen ein Netz, das sie zulässt, und der Funktionsumfang
  unterscheidet sich je nach Gerät und System.
- **Ihre Chats liegen nur auf Ihren Geräten.** Wir haben keine Kopie und können
  sie nicht wiederherstellen. Sichern Sie, was Ihnen wichtig ist.
- *Für alle löschen* bittet die Geräte der anderen, eine Nachricht zu löschen.
  Dass jede Kopie verschwindet, können wir nicht zusagen.

## 5. Ihre ChatCube ID, Ihr Schlüssel und Ihre Geräte

5.1 Ihre ChatCube ID ist ein kryptografischer Schlüssel auf Ihrem Gerät. **Wer
den Schlüssel hat, kann in Ihrem Namen handeln.** Schützen Sie Ihre Geräte,
setzen Sie ein Passwort, wenn andere Zugang haben, und geben Sie Schlüssel,
Passwort, die sechs Wörter eines Ersatzschlüssels oder einen Kopplungscode nie
weiter.

5.2 **Einen verlorenen Schlüssel oder ein vergessenes Passwort können wir nicht
ersetzen.** Sie können selbst vorsorgen: mit einem Ersatzschlüssel auf einem
zweiten Gerät, mit einer Sicherung oder mit der Kontowiederherstellung.

5.3 Die **Kontowiederherstellung** ist ausgeschaltet, bis Sie sie einschalten.
Das Relay bewahrt dann eine Kopie Ihres Schlüssels auf, die wir technisch öffnen
könnten. Wir verwenden sie nur, um Ihnen Ihre ID zurückzugeben. Wer Ihre E-Mails
lesen kann, kann dann auch Ihre ID wiederherstellen; schützen Sie deshalb auch
Ihr Postfach.

5.4 Ist ein Gerät verloren gegangen oder vermuten Sie, dass jemand anderes Ihre
ID nutzt, melden Sie das Gerät sofort ab oder entfernen Sie es (*Einstellungen >
Netzwerke > Geräte*). Können Sie das nicht, sagen Sie uns Bescheid.

5.5 Eine ID ist für Sie bestimmt oder für das Unternehmen oder die Organisation,
für die Sie handeln. Verkaufen oder vermieten Sie sie nicht.

## 6. Große Dateien und Speichertarife

6.1 Eine Datei über 64 MB wird über die **ULTRA OS Cloud** gesendet, den
Online-Speicher eines ULTRA-OS-Kontos. ChatCube verschlüsselt die Datei auf Ihrem
Gerät, bevor sie dort gespeichert wird. Zum *Senden* einer solchen Datei brauchen
Sie ein Konto mit einem Speichertarif, zum *Empfangen* weder das eine noch das
andere.

6.2 **Kostenloser Speicher.** Jedes ULTRA-OS-Konto hat eine kostenlose Menge
Online-Speicher, derzeit **5 GB** (30. Dezember 2026). Das Senden von Dateien
über 64 MB mit ChatCube ist im kostenlosen Speicher derzeit **nicht enthalten**.

6.3 **Bezahlte Tarife** geben Ihrem Konto insgesamt mehr Speicher, monatsweise
oder - wo angeboten - jahresweise, und ChatCube kann damit Dateien von derzeit
bis zu je **2 GB** senden. Die Größe eines Tarifs ist der gesamte Speicher des
Kontos; die kostenlose Menge ist darin enthalten.

6.4 **Die aktuelle kostenlose Menge, die angebotenen Tarife und ihre Preise**
finden Sie jederzeit unter **<https://store.ultraos.eu/storage/>**. Wir
wiederholen die Preise hier nicht, weil sie sich ändern können; maßgeblich ist,
was der Store Ihnen bei der Bestellung anzeigt. Gegenüber Verbrauchern
angezeigte Preise enthalten die Mehrwertsteuer. Wie viel Ihr eigenes Konto hat
und belegt, zeigt ChatCube unter *Einstellungen > Netzwerke > Cloud-Speicher*.
[Die Seite und die Tarife erscheinen, sobald der Speicher im Store eingeschaltet
ist. Bis dahin darf dieser Abschnitt nicht veröffentlicht werden.]

<div id="storage-plans" data-lang="de"></div>

6.5 Ein Tarif ist ein eigener Vertrag. Sie bestellen ihn im UltraStore mit Ihrem
ULTRA-OS-Konto, nie durch die Nutzung von ChatCube, und es gelten die
Bedingungen und die Belehrung über Ihr Widerrufsrecht, die bei der Bestellung
angezeigt werden [Kundenbedingungen und Widerrufsbelehrung des
UltraStore: noch zu schreiben, dann Link]. Kurz gefasst:

- Er verlängert sich um den gewählten Zeitraum, bis Sie kündigen. Kündigen können
  Sie jederzeit auf der Speicherseite, zum Ende des bezahlten Zeitraums.
- **Ändern wir einen Tarif oder seinen Preis, gilt das für neue Bestellungen.**
  Ihr laufender Tarif behält seine Größe und seinen Preis.
- Ein größerer oder kleinerer Tarif ist eine neue Bestellung. Der bisherige endet
  mit seinem bezahlten Zeitraum; der Rest wird nicht erstattet. Ihre gesetzlichen
  Rechte bleiben unberührt.
- Endet ein Tarif, hat Ihr Konto wieder die kostenlose Menge. **Gespeichertes
  wird deswegen nicht gelöscht**; Sie können es abrufen, verschieben und löschen,
  Neues aber erst speichern, wenn wieder Platz ist.

6.6 Eine große Datei bleibt in Ihrem Speicher und zählt dort mit, bis Sie ihre
Nachricht für alle löschen oder die Zeit abgelaufen ist, die Sie in ChatCube
eingestellt haben. Danach können die anderen sie nicht mehr abrufen.

## 7. Was nicht erlaubt ist

7.1 Sie sind verantwortlich für das, was Sie senden, für die Namen und
Beschreibungen, die Sie wählen, und für die Gruppen, die Ihnen gehören. Nutzen
Sie ChatCube nur im Rahmen der Gesetze und achten Sie die Rechte anderer.

7.2 Sie dürfen ChatCube nicht nutzen, um:

- Darstellungen des sexuellen Missbrauchs von Kindern zu senden, anzubieten oder
  zu suchen, Menschen unter 18 Jahren zu sexualisieren oder sich Minderjährigen
  mit sexueller Absicht zu nähern;
- Menschen zu bedrohen oder Gewalt gegen eine Person oder Gruppe zu verherrlichen
  oder zu ihr aufzurufen;
- Rassismus oder Hass zu verbreiten: Menschen wegen ihrer Herkunft, Hautfarbe,
  Religion, ihres Geschlechts, ihrer Sexualität oder einer Behinderung
  anzugreifen;
- Drogen, Waffen oder andere verbotene Waren zu verkaufen, zu kaufen oder zu
  vermitteln;
- Terrorismus oder andere schwere Straftaten zu planen, zu finanzieren, zu
  verherrlichen oder dafür anzuwerben;
- Menschen zu belästigen, ihnen nachzustellen, sie zu erpressen oder zu mobben;
- intime oder private Inhalte anderer ohne deren Einwilligung zu
  veröffentlichen;
- Menschen zu betrügen, sich als jemand anderes auszugeben oder Passwörter oder
  Daten zu stehlen;
- Schadsoftware zu verbreiten;
- unerwünschte Werbung oder Massennachrichten zu senden oder massenhaft IDs
  anzulegen;
- Urheberrechte, Marken oder andere Rechte zu verletzen.

**Solche Inhalte und Personen, die andere missbrauchen oder schikanieren, dulden
wir nicht.** Die Anwendung lässt Sie diese Regeln in Kurzform bestätigen, bevor
Ihre ID entsteht; maßgeblich ist diese Liste.

7.3 Sie dürfen das Relay nicht angreifen oder überlasten, seine Grenzen oder
Sperren nicht umgehen und dort keine Daten über andere Personen sammeln. Die
Suche nach Sicherheitslücken in guter Absicht ist willkommen: Verwenden Sie nur
eigene Konten, berühren Sie keine Daten anderer und informieren Sie zuerst uns
unter [security@ultraos.eu].

7.4 Sie dürfen ChatCube bei der Arbeit nutzen. Sie dürfen eigene Software für das
Relay schreiben, solange sie diese Bedingungen und die Grenzen des Relays
einhält.

## 8. Schutz vor unerwünschtem Kontakt, Meldungen und unsere Maßnahmen

8.1 **Was Sie selbst tun können.** Wer Sie noch nicht kennt, kann einen Chat nur
anfragen. Bis Sie annehmen, kann diese Person Sie weder anrufen noch sehen, ob
Sie online sind. Sie können die Anfrage löschen oder die Person jederzeit
blockieren; sie erfährt davon nichts.

8.2 **Gruppen.** Wem eine öffentliche Gruppe gehört, der kann Mitglieder
entfernen und sperren, und wir erwarten das, wenn Mitglieder gegen diese
Bedingungen verstoßen.

8.3 **Melden.** Melden Sie uns rechtswidrige Inhalte oder Verstöße gegen diese
Bedingungen mit ***Melden…*** in ChatCube: im Menü eines Chats, einer Nachricht
oder einer Anfrage und bei einer öffentlichen Gruppe. Wir können Ihre Nachrichten
nicht lesen; die Meldung enthält deshalb, was Sie auswählen: den Grund, Ihre Worte
und den Text der gemeldeten Nachrichten. Bilder und Dateien werden nie mitgesendet.
Die Person erfährt nichts davon.

Sie können auch an **[abuse@ultraos.eu]** schreiben, zum Beispiel ohne ChatCube ID.
Bitte geben Sie dann an:

- was geschehen ist und warum Sie es für rechtswidrig oder für einen Verstoß
  halten;
- die ChatCube ID der Person oder den Namen der öffentlichen Gruppe;
- die betreffenden Nachrichten oder Bilder, so wie Sie sie gesehen haben, mit
  Uhrzeit - **nicht bei Darstellungen des sexuellen Missbrauchs von Kindern:
  Kopieren oder versenden Sie diese nicht, sondern wenden Sie sich an die
  Polizei**;
- Ihren Namen und Ihre E-Mail-Adresse und dass Sie die Meldung nach bestem
  Wissen abgeben. Beim sexuellen Missbrauch von Kindern können Sie Ihren Namen
  weglassen.

ChatCube zeigt Ihnen, dass Ihre Meldung bei uns angekommen ist; eine Meldung per
E-Mail bestätigen wir per E-Mail. Wir entscheiden unverzüglich, sorgfältig und ohne
Willkür und teilen Ihnen das Ergebnis per E-Mail mit. *Melden…* in den Chats anderer
Messenger geht an diese Messenger, nicht an uns.

8.4 **Wie wir prüfen.** Wir durchsuchen keine Nachrichten und könnten es auch
nicht. Wir prüfen, was wir sehen können - Anzeigenamen, Gruppennamen und
-beschreibungen sowie technische Anzeichen von Missbrauch wie massenhafte
Anfragen -, und was uns gemeldet wird. Es entscheidet ein Mensch, keine
Maschine. Nur die Grenzen aus Abschnitt 4.3 wirken automatisch.

8.5 **Was wir tun können.** Sind Inhalte rechtswidrig oder verstößt jemand gegen
diese Bedingungen, können wir je nach Schwere:

- die Person auffordern, damit aufzuhören oder einen Namen oder eine Beschreibung
  zu ändern;
- eine öffentliche Gruppe aus der Liste nehmen oder schließen;
- eine ID auf unserem Relay für eine Zeit einschränken oder sperren;
- den Vertrag beenden (Abschnitt 12.3) und die ID dauerhaft sperren.

Wir wählen das mildeste Mittel, das wirkt, und berücksichtigen, wie schwer der
Fall ist, wie oft er vorkam und welche Rechte die Beteiligten haben, auch die
Meinungsfreiheit. Wer wiederholt offensichtlich rechtswidrige Inhalte sendet oder
wiederholt offensichtlich unbegründete Meldungen abgibt, kann nach einer Warnung
für eine angemessene Zeit ausgeschlossen werden.

8.6 **Wir begründen das.** Schränken wir Sie ein, teilen wir Ihnen per E-Mail mit,
was wir getan haben, warum, auf welcher gesetzlichen oder vertraglichen Grundlage
und wie Sie widersprechen können - es sei denn, das Gesetz verbietet es. ChatCube
zeigt den Grund auch, wenn sich eine gesperrte ID anmeldet.

8.7 **Sie können widersprechen.** Schreiben Sie innerhalb von [sechs Monaten] an
[abuse@ultraos.eu]. Nach Möglichkeit prüft jemand den Fall erneut, der an der
ersten Entscheidung nicht beteiligt war. Der Weg zu den Gerichten steht Ihnen
jederzeit offen.

8.8 **Kontaktstelle für Behörden und Nutzer** nach Art. 11 und 12 des Gesetzes
über digitale Dienste der EU (DSA): [dsa@ultraos.eu], auf Deutsch oder Englisch.

## 9. Andere Messenger

9.1 ChatCube kann sich mit Ihrem eigenen Konto bei anderen Messengern anmelden.
Sie brauchen dieses Konto, und zwischen Ihnen und dem Betreiber gelten **dessen
Bedingungen und Datenschutzerklärung**. Wir sind daran nicht beteiligt und haben
darauf keinen Einfluss.

9.2 ChatCube ist eine unabhängige Anwendung. Sie wird **nicht von Telegram,
Signal, Matrix, Mastodon, Mattermost, Zulip oder einem anderen Messenger
hergestellt, geprüft oder genehmigt**; deren Namen gehören ihren Inhabern. Für
Telegram nutzt ChatCube die Telegram-API und ist Teil des Telegram-Ökosystems.

9.3 Ein Betreiber kann seine Schnittstelle ändern oder Konten einschränken, die
andere Anwendungen nutzen. Wir können nicht zusagen, dass ein Messenger verbunden
bleibt, und können einen entfernen, wenn sein Betreiber oder das Gesetz es
verlangt.

9.4 Die meisten dieser Messenger verschlüsseln in ChatCube nicht Ende zu Ende. Wo
sie es tun, zeigt die Anwendung es an.

## 10. Karten, Übersetzungen und andere Inhalte

10.1 Karten und Orte stammen von OpenStreetMap (© OpenStreetMap-Mitwirkende). Sie
können falsch sein; verlassen Sie sich im Notfall nicht darauf.

10.2 Nachrichten übersetzt eine Maschine auf Ihrem Gerät. Übersetzungen enthalten
Fehler. Stützen Sie keine wichtigen Entscheidungen darauf.

10.3 Für Websites, zu denen Links in Nachrichten führen, sind wir nicht
verantwortlich.

## 11. Verfügbarkeit, Aktualisierungen und Änderungen des Dienstes

11.1 Wir betreiben das Relay mit Sorgfalt, aber nicht ohne Unterbrechung:
Wartung, Störungen und Angriffe kommen vor. Längere geplante Unterbrechungen
kündigen wir an, soweit wir können.

11.2 Wir stellen die Aktualisierungen bereit, die nötig sind, damit ChatCube
vertragsgemäß bleibt, einschließlich Sicherheitsaktualisierungen, solange das
Gesetz es verlangt. Bitte installieren Sie sie; ChatCube und das Relay müssen
manchmal gemeinsam aktualisiert werden, und eine alte Version kann sich dann
nicht mehr anmelden. Installieren Sie eine Aktualisierung nicht in angemessener
Zeit, obwohl wir Sie darüber informiert haben, haften wir nicht für einen Mangel,
der allein darauf beruht.

11.3 Darüber hinaus können wir den Dienst aus einem **triftigen Grund** ändern: um
ihn an neue Technik oder mehr Nutzer anzupassen, für die Sicherheit, gegen
Missbrauch, wegen des Gesetzes oder um ihn zu verbessern. Ihnen entstehen dadurch
keine zusätzlichen Kosten, und wir informieren Sie klar und verständlich.
Beeinträchtigt eine Änderung Ihre Nutzung mehr als nur unerheblich, teilen wir
Ihnen mindestens [30 Tage] vorher per E-Mail mit, was sich wann ändert und welche
Rechte Sie haben. Sie können den Vertrag dann innerhalb von 30 Tagen nach unserer
Mitteilung oder, wenn das später ist, nach der Änderung unentgeltlich beenden.

## 12. Laufzeit und Ende des Vertrags

12.1 Der Vertrag läuft auf unbestimmte Zeit.

12.2 **Sie können ihn jederzeit** ohne Angabe von Gründen **beenden**, indem Sie
Ihre ID löschen:

- in ChatCube auf Ihrem Hauptgerät unter *Einstellungen > Extras > Meine ID
  löschen*; oder
- ohne die Anwendung unter <https://relay-chatcube.ultraos.eu/delete-id>, mit der
  bestätigten E-Mail-Adresse Ihrer ID.

Ist beides nicht möglich, schreiben Sie an [support@ultraos.eu]. Was gelöscht wird
und was bleibt, steht in der Datenschutzerklärung (Abschnitt 7.2). Das Entfernen der
Anwendung von Ihrem Gerät beendet den Vertrag nicht.

12.3 **Wir können ihn** mit einer Frist von [zwei Monaten] in Textform kündigen.
Aus wichtigem Grund können beide Seiten ihn fristlos beenden; für uns ist das vor
allem ein schwerer oder trotz Abmahnung wiederholter Verstoß gegen Abschnitt 7.

12.4 Endet der Vertrag, funktioniert Ihre ID auf unserem Relay nicht mehr, und
dort wartende Nachrichten werden gelöscht. Löschen Sie Ihre ID in ChatCube, werden
auch auf Ihren Geräten Ihr Schlüssel, Ihre Kontakte und Ihre ChatCube-Chats
gelöscht: Sichern Sie vorher, was Sie behalten möchten. **Eine gelöschte ID kann
nicht zurückgeholt werden**, auch nicht von uns.

12.5 Ein Speichertarif (Abschnitt 6) und Ihr ULTRA-OS-Konto sind eigene Verträge
und enden nicht mit diesem. Kündigen Sie sie gesondert.

12.6 Stellen wir das Relay endgültig ein, sagen wir es Ihnen mindestens [drei
Monate] vorher. Die Software bleibt quelloffen, und jeder kann ein Relay
betreiben.

## 13. Rechte an Inhalten und Namen

13.1 Was Sie schreiben und senden, gehört Ihnen. Sie erlauben uns nur, was der
Dienst technisch braucht: es verschlüsselt zu speichern, an die Empfänger
weiterzugeben und zu löschen - und die Namen und Beschreibungen, die Sie wählen,
denen zu zeigen, für die sie bestimmt sind.

13.2 Die MIT-Lizenz für die Software gibt keine Rechte an unseren Namen und Logos
„ChatCube“ und „ULTRA OS“ [prüfen, welche Marken eingetragen sind].

## 14. Mängel und Haftung

14.1 Hat der Dienst Mängel, stehen Ihnen die gesetzlichen Rechte zu. Gelten für den
Vertrag eines Verbrauchers die Regeln für digitale Produkte (§§ 327 ff. BGB),
schränken diese Bedingungen sie nicht ein.

14.2 Wir haften **unbeschränkt** für Vorsatz und grobe Fahrlässigkeit, für
Schäden aus der Verletzung des Lebens, des Körpers oder der Gesundheit, nach dem
Produkthaftungsgesetz sowie soweit wir eine Garantie übernommen oder einen Mangel
arglistig verschwiegen haben.

14.3 Bei einfacher Fahrlässigkeit haften wir nur, wenn wir eine wesentliche
Vertragspflicht verletzen, also eine Pflicht, deren Erfüllung die ordnungsgemäße
Durchführung des Vertrags überhaupt erst ermöglicht und auf deren Einhaltung Sie
regelmäßig vertrauen dürfen. Unsere Haftung ist dann auf den vertragstypischen,
vorhersehbaren Schaden begrenzt.

14.4 Im Übrigen ist unsere Haftung für einfache Fahrlässigkeit ausgeschlossen. Das
gilt auch zugunsten unserer Mitarbeiter und Erfüllungsgehilfen.

14.5 Für den Verlust von Daten haften wir nach diesen Regeln nur in Höhe dessen,
was die Wiederherstellung bei ordnungsgemäßer Sicherung gekostet hätte. Das gilt
nicht in den Fällen von Abschnitt 14.2.

14.6 Für die Software als quelloffene Software, die außerhalb dieses Vertrags aus
dem Quellcode bezogen wird, gilt die MIT-Lizenz.

## 15. App-Stores

15.1 Haben Sie ChatCube aus einem App-Store, gelten für den Bezug zusätzlich
dessen Bedingungen.

15.2 **Apple App Store.** Dieser Vertrag besteht zwischen Ihnen und uns, nicht mit
Apple. Für die Anwendung und ihren Inhalt sind allein wir verantwortlich.

- Sie dürfen sie auf Apple-Geräten nutzen, die Ihnen gehören oder über die Sie
  verfügen, so wie es die Nutzungsregeln von Apple erlauben, auch über die
  Familienfreigabe oder Volumenlizenzen. Ihre Rechte am Quellcode aus der
  MIT-Lizenz bleiben bestehen.
- Apple ist nicht verpflichtet, sie zu pflegen oder Support zu leisten.
- Entspricht sie einer Gewährleistung nicht, können Sie das Apple mitteilen, und
  Apple erstattet den Kaufpreis, falls Sie einen gezahlt haben. Soweit gesetzlich
  zulässig, hat Apple keine weitere Gewährleistungspflicht.
- Für Ansprüche wegen der Anwendung sind wir zuständig, nicht Apple:
  Produkthaftung, gesetzliche Anforderungen, Verbraucherschutz und Ansprüche,
  dass sie Rechte Dritter verletzt.
- Sie bestätigen, dass Sie sich nicht in einem Land befinden, das einem Embargo
  der USA unterliegt, und nicht auf einer US-Liste gesperrter oder eingeschränkter
  Personen stehen.
- Sie müssen die geltenden Bedingungen Dritter einhalten, etwa die Ihres
  Mobilfunkvertrags.
- Apple und seine Tochtergesellschaften sind Drittbegünstigte dieser Bedingungen
  und können sie Ihnen gegenüber durchsetzen.

## 16. Änderungen dieser Bedingungen

16.1 Wir können diese Bedingungen aus einem triftigen Grund ändern, etwa wegen
eines neuen Gesetzes, eines Urteils, einer neuen Funktion oder einer Lücke, die
sich gezeigt hat.

16.2 Änderungen teilen wir Ihnen mindestens **sechs Wochen** vor ihrem
Inkrafttreten in Textform mit, per E-Mail oder in der Anwendung, und zeigen, was
sich ändert. Ist Ihre Zustimmung nötig, fragt die Anwendung Sie danach, wie beim
Erstellen Ihrer ID.

16.3 **Eine Änderung, die das Verhältnis der beiderseitigen Leistungen zu Ihrem
Nachteil verschiebt, gilt nur, wenn Sie ihr zustimmen.** Ihr Schweigen ist keine
Zustimmung. Stimmen Sie nicht zu, gelten die bisherigen Bedingungen weiter; wir
können den Vertrag dann nach Abschnitt 12.3 kündigen.

16.4 Ohne Ihre Zustimmung dürfen wir nur Änderungen vornehmen, die für Sie
ausschließlich vorteilhaft sind, die eine neue Funktion beschreiben, ohne
bestehende zu berühren, oder die das Gesetz verlangt.

## 17. Recht, Streitigkeiten und Schlussbestimmungen

17.1 Es gilt deutsches Recht ohne das UN-Kaufrecht. Sind Sie Verbraucher und leben
in einem anderen Staat, behalten Sie den Schutz der zwingenden Vorschriften dieses
Staates.

17.2 Sind Sie Kaufmann, juristische Person des öffentlichen Rechts oder
öffentlich-rechtliches Sondervermögen, ist Gerichtsstand [Olpe / Siegen]. Für
Verbraucher gelten die gesetzlichen Regeln.

17.3 Zur Teilnahme an einem Streitbeilegungsverfahren vor einer
Verbraucherschlichtungsstelle sind wir [weder bereit noch verpflichtet]
(§ 36 VSBG). [Bestätigen. Ein Unternehmen mit höchstens zehn Beschäftigten am
31. Dezember des Vorjahres muss das nicht angeben.]

17.4 Ist eine Bestimmung unwirksam, bleiben die übrigen wirksam; an ihre Stelle
tritt das Gesetz.

17.5 Diese Bedingungen gibt es auf Deutsch und auf Englisch. Weichen sie
voneinander ab, gilt die [deutsche] Fassung; für Verbraucher nur, soweit sie
dadurch nicht benachteiligt werden.

## 18. Kontakt

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Deutschland

Geschäftsführung: […]  
Handelsregister: […]  
Umsatzsteuer-ID: […]  
E-Mail: [support@ultraos.eu] · Telefon: […]
