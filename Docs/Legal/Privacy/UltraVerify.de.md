# Datenschutzerklärung — UltraVerify

**Version 0.2 (Entwurf zur rechtlichen Prüfung) · 1. Januar 2027**

Diese Erklärung beschreibt, welche personenbezogenen Daten **UltraVerify**
verarbeitet, wer sie zu welchem Zweck erhält und welche Rechte Sie nach der
Datenschutz-Grundverordnung (DSGVO) haben. UltraVerify ist der Dienst unter
[verify.ultraos.eu] und die Anwendung UltraVerify, mit denen die ULTRA OS
Development GmbH prüft, wer eine Person ist und wie alt sie ist, wer hinter
einem Unternehmen, einem Einzelunternehmer, einem Verein, einer Schule, einer
Hochschule oder einer Behörde steht und wer dafür handeln darf.

Sie wird unter www.ultraos.eu veröffentlicht. Sie gilt nicht für Ihr
ULTRA-OS-Konto, für UltraStore und für die Website; diese haben jeweils eine
eigene Erklärung.

> **Prüfstatus.** Dieser Text wurde aus dem Quellcode des Portals 0.36.0 und der
> Anwendung 0.1.0 erstellt, in dem UltraVerify ausgeschaltet ist. Die Angaben in eckigen
> Klammern (`[…]`) sind auszufüllen, und der gesamte Text ist vor der
> Veröffentlichung anwaltlich zu prüfen. Die offenen Fragen sind L1 (jetzt für die Daten aller, nicht nur der Herausgeber), L3, L4,
> L7 und L10 im Projektarchiv (Docs/Research/UltraVerifyDesignProposal.md, §7).

## 1. Verantwortlicher

ULTRA OS Development GmbH  
An den Klippen 23  
57462 Olpe  
Deutschland

E-Mail: [privacy@ultraos.eu]  
Geschäftsführung: […]  
Handelsregister: […]  
Datenschutzbeauftragte/r: [Name und Kontakt, oder „keine/r, da nicht
vorgeschrieben“ - in der rechtlichen Prüfung bestätigen]

## 2. Das Wichtigste in Kürze

- **Über jede Prüfung entscheidet ein Mensch.** Kein Programm lehnt jemanden ab.
- Wir sehen uns Ihr Ausweisdokument **in einem Videogespräch** an oder auf
  **einem Bild, das Sie senden** - Sie wählen. Wir zeichnen das Gespräch nicht
  auf und schreiben die Nummer des Dokuments nicht auf. Ein Bild wird auf Ihrem
  eigenen Gerät als Kopie gekennzeichnet und seine Nummer abgedeckt, bevor es
  gesendet wird, und gelöscht, sobald darüber entschieden ist.
- **Ein Dienst erfährt nur dann etwas über Sie, wenn Sie Ja sagen**, und nur das
  eine: dass Sie 18 oder älter sind, nicht Ihren Geburtstag. Sie sehen, wem was
  mitgeteilt wurde, und können es jederzeit beenden. Niemand erfährt, dass Sie
  etwas *nicht* nachgewiesen haben.
- Ihr **Name und Ihr Geburtstag** werden verschlüsselt aufbewahrt. Öffnen können
  sie nur Mitarbeitende mit einer besonderen Rolle und einem zweiten
  Anmeldefaktor, nur für eine offene Prüfung, und jedes Mal wird protokolliert.
- Ein Schriftstück, das Sie senden, wird verschlüsselt und gelöscht, sobald
  darüber entschieden ist, spätestens nach 14 Tagen.
- Die öffentliche Seite einer Organisation nennt keine Person, die für sie
  handelt. **Sind Sie Einzelunternehmer, ist Ihr Name der Name der Organisation
  und steht dort.**
- Ihre Identitätsprüfung können Sie jederzeit selbst löschen.
- Wir verkaufen Ihre Daten nicht, zeigen hier keine Werbung und bilden keine
  Profile.

## 3. Was UltraVerify auf unseren Servern speichert

| Daten | Was das ist | Wie lange |
|---|---|---|
| Ihr Konto | Die Nummer Ihres ULTRA-OS-Kontos; dessen Name und E-Mail-Adresse bleiben beim Konto | Solange die Prüfung oder der Nachweis besteht |
| Ihr Antrag | Art, Name, Land, Register und Nummer der Organisation, ihre USt-IdNr. und Website, wenn Sie sie nennen, Ihre Stellung und weshalb Sie für sie handeln dürfen | [Bis Ihr Konto gelöscht wird; eine kürzere Frist für abgelehnte und verfallene Prüfungen ist zu entscheiden - L10] |
| Der Registereintrag | Name, Register, Nummer und Anschrift der Organisation, wie sie im amtlichen Register stehen, und wann wir ihn gelesen haben. Bei Einzelunternehmern können das Name und Privatanschrift einer Person sein | Solange wir die Organisation führen [L10] |
| Was unsere Mitarbeitenden notieren | Zum Beispiel, wer im Eintrag genannt ist, wer eine Vollmacht unterschrieben hat oder woher wir wissen, dass eine USt-IdNr. Ihre ist. Verschlüsselt (3.1) | Bis es ersetzt wird, Sie Ihre Identitätsprüfung löschen oder Ihr Konto gelöscht wird |
| Der Brief | Die Anschrift, an die er ging, wann, ein Fingerabdruck (Hash) seines Codes und die Fehlversuche | Mit der Prüfung |
| Ihre Identität | Ihr Name und Geburtstag, wie sie in Ihrem Dokument stehen, verschlüsselt (3.1). Die Art des Dokuments, das ausstellende Land, sein letzter Gültigkeitstag, wann und wie wir es geprüft haben und welche Mitarbeiterin oder welcher Mitarbeiter es war. Ein mit einem geheimen Schlüssel gebildeter Fingerabdruck aus Name, Geburtstag und Land, um zu bemerken, wenn eine Person mehrere Konten nutzt | Bis Sie sie löschen, eine neue Prüfung an ihre Stelle tritt oder Ihr Konto gelöscht wird. Sie wird nicht von selbst gelöscht, wenn Ihr Dokument abläuft [bestätigen - L10] |
| Ein Bild Ihres Dokuments | Das Bild, wie Ihr Gerät es vorbereitet hat - gekennzeichnet, ohne die Nummer, ohne den Ort und das Gerät, die eine Kamera hineinschreibt -, verschlüsselt | Bis darüber entschieden ist, höchstens 14 Tage; täglich wird geprüft, ob eines übrig ist |
| Ihr Alter | Dass Sie 16 oder älter sind, oder 18 oder älter; wann und wie wir es geprüft haben, und wer von uns. Nicht Ihr Geburtstag: der gehört zu Ihrer Identität | Bis Sie es löschen, eine neue Prüfung an die Stelle tritt oder Ihr Konto gelöscht wird. Es bleibt bestehen, wenn Ihr Ausweis abläuft und wenn Sie nur die Prüfung Ihrer Identität löschen |
| Ihre Telefonnummer, wenn Sie sie nachweisen | **Nicht die Nummer**: ein mit einem geheimen Schlüssel gebildeter Fingerabdruck (Hash) und ihre letzten zwei Ziffern. Von einem Code, den wir Ihnen per SMS senden: sein Hash, wann und die Fehlversuche | Das zur Nummer, bis Sie es löschen oder Ihr Konto gelöscht wird; das zu einem Code etwa einen Monat |
| Das Zeichen neben Ihrem Namen, wenn Sie es wollen | Dass Sie es wollen, und ein Fingerabdruck des Namens, neben dem es steht | Bis Sie es entfernen |
| Wem was mitgeteilt wurde | Welchem Dienst welche Aussage über Sie mitgeteilt wurde, zum ersten und zum letzten Mal, und ob Sie es beendet haben - nicht, wie die Antwort lautete | 24 Monate nach dem letzten Mal |
| Ein Code, den Sie zeigen | Dass Sie einen erstellt haben und für welche Aussage, im Protokoll. Der Code selbst wird nicht aufbewahrt, und auch nicht, wer ihn geprüft hat | [Frist - L10] |
| Das Videogespräch | Wann es Ihnen passt, der Termin und die Adresse des Gesprächs. **Keine Aufzeichnung, kein Bild, keine Dokumentnummer** | Mit der Prüfung |
| Schriftstücke, die Sie senden | Eine schriftliche Vollmacht als PDF, PNG oder JPEG, verschlüsselt | Bis darüber entschieden ist, höchstens 14 Tage |
| Nachrichten | Unsere Fragen, Ihre Antworten, eine Ablehnung mit ihrem Grund und Ihre Erwiderung | Mit der Prüfung |
| Wer für eine Organisation handelt | Die Nummer Ihres Kontos, auf welcher Grundlage, seit wann und bis wann | Bis Ihr Konto gelöscht wird |
| Eine Einladung | Die E-Mail-Adresse einer Person, die ebenfalls für eine Organisation handeln soll | Bis sie angenommen wird, höchstens 14 Tage |
| Protokoll | Wer von unseren Mitarbeitenden wann was getan hat, mit Nummern statt Namen | [Frist - L10] |

### 3.1 Wie sensible Daten geschützt sind

Namen, Geburtstage, Schriftstücke und die Notizen unserer Mitarbeitenden über
Personen sind verschlüsselt (AES-256-GCM), mit einem Schlüssel, der in keiner
Datenbank und in keiner Sicherung einer Datenbank liegt. Die Verbindung zum
Dienst ist verschlüsselt (TLS).

### 3.2 Wer diese Daten lesen kann

- **Alle**: die öffentliche Seite einer *bestätigten* Organisation - ihr Name,
  ihre Art, ihr Land, Register und Nummer, ihre nachgewiesene Website, seit wann
  sie bestätigt ist und was wir geprüft haben. Nicht ihre Anschrift und niemanden,
  der für sie handelt. Haben Sie das Zeichen eingeschaltet: *Identity checked*
  neben Ihrem Namen unter Ihren Bewertungen und eine Seite, die sagt, was wann
  geprüft wurde.
- **Ein Dienst, dem Sie Ja gesagt haben**: was die Zustimmungsseite genannt hat -
  dass Sie 16 oder 18 oder älter sind, den Namen in Ihrem Dokument oder die
  Organisationen, für die Sie handeln -, wie und wann es geprüft wurde. Bisher
  können nur Dienste von ULTRA OS danach fragen.
- **Wem Sie einen Code zeigen**: die eine Aussage darauf, Ihren Vornamen und den
  Anfangsbuchstaben Ihres Nachnamens.
- **Unsere Mitarbeitenden** sehen die Prüfungen. Verschlüsselte Daten öffnen sich
  nur für die Rolle *Verifier* mit einem zweiten Anmeldefaktor.
- **Wer für dieselbe Organisation handelt**, sieht den Namen Ihres Kontos und seit
  wann Sie für sie handeln.
- **UltraStore** erfährt, ob Sie identifiziert wurden und für welche bestätigten
  Organisationen Sie handeln, nicht Ihren Namen oder Geburtstag.
- **Das Affiliate-Programm** erfährt, ob wir Sie getroffen haben und Sie volljährig
  sind, ob Ihre Auszahlungen an den geprüften Namen gehen, und einen
  Fingerabdruck, an dem es ein zweites Profil derselben Person bemerkt. Nicht
  Ihren Namen oder Geburtstag. Was das Programm früher selbst von Ihrem Dokument
  aufgeschrieben hat, wird hierher übernommen und dort gelöscht.

### 3.3 Unsere Rolle

Verantwortlicher ist die ULTRA OS Development GmbH (Art. 4 Nr. 7 DSGVO). Diese
Unternehmen verarbeiten Daten in unserem Auftrag nach einem Vertrag (Art. 28
DSGVO):

| Leistung | Auftragsverarbeiter | Ort |
|---|---|---|
| Hosting | [Name, Anschrift] | [Deutschland / EU] |
| Versand von E-Mails | [Name, Anschrift] | [EU] |
| Versand eines Codes per SMS (Ihre Nummer und der Code) | BudgetSMS [Unternehmen, Anschrift] | [EU] |
| Das Videogespräch | [Name, Anschrift] | [EU; bei einem Land außerhalb der EU die Garantie] |

## 4. Wozu und auf welcher Grundlage wir sie verarbeiten

| Zweck | Rechtsgrundlage |
|---|---|
| Prüfung der Organisation, für die Sie den Antrag stellen, und Ihrer Befugnis, für sie zu handeln, sowie Anzeige des Ergebnisses | Art. 6 Abs. 1 lit. b DSGVO bei Einzelunternehmern; bei Personen, die für eine Organisation handeln, Art. 6 Abs. 1 lit. f: unser Interesse und das der Käufer, zu wissen, dass ein Verkäufer ist, wer er zu sein angibt [bestätigen] |
| Prüfung Ihrer Identität, Ihres Alters oder Ihrer Telefonnummer auf Ihren Wunsch und die Anzeige dort, wo Sie sie wollen | Art. 6 Abs. 1 lit. b DSGVO [bestätigen] |
| Mitteilung an einen Dienst, dem Sie es erlaubt haben | Art. 6 Abs. 1 lit. a DSGVO: Ihre Einwilligung, die Sie jederzeit unter *Who was told* mit Wirkung für die Zukunft widerrufen können |
| Was ein Marktplatz über seine Verkäufer wissen muss | Art. 6 Abs. 1 lit. c DSGVO mit Art. 30 des Gesetzes über digitale Dienste [wenn er für uns gilt - L4] |
| Bemerken derselben Person hinter mehreren Konten, ähnlicher Namen und von Missbrauch; das Protokoll | Art. 6 Abs. 1 lit. f DSGVO: Verhinderung von Betrug |

Ohne diese Daten können wir Sie oder die Organisation nicht bestätigen. Ein neuer
Herausgeber in UltraStore muss geprüft sein, ebenso ein neuer Affiliate; alles
andere in ULTRA OS lässt sich ohne Prüfung nutzen.

## 5. Andere Server, mit denen UltraVerify Verbindung aufnimmt, und wozu

### 5.1 VIES, der Dienst der Europäischen Kommission für USt-IdNrn.

Nennen Sie eine USt-IdNr., fragen wir VIES (`ec.europa.eu`), ob sie gültig ist und
wem sie gehört, bei Ihrem Antrag und alle sechs Monate. Wir senden die USt-IdNr. und
unsere eigene. Wir bewahren die Antwort auf: ob sie gültig ist, den Namen, den
Zeitpunkt und das Aktenzeichen der Anfrage.

### 5.2 Die Website der Organisation

Wollen Sie eine Website nachweisen, liest unser Server dort die Datei
`/.well-known/ultraverify.txt`, wenn Sie *Check it now* drücken und alle sechs
Monate. Die Website sieht die Adresse unseres Servers, nicht Ihre.

### 5.3 Die Post

Der Brief geht mit der Post [Unternehmen] an die Anschrift der Organisation im
Register.

### 5.4 Links für unsere Mitarbeitenden

Unsere Mitarbeitenden öffnen Register in ihrem eigenen Browser und geben ein, was sie
suchen: den Namen oder die Nummer der Organisation.

### 5.5 Die Anwendung auf Ihrem Gerät

Die Anwendung UltraVerify spricht mit UltraVerify und mit Ihrem ULTRA-OS-Konto und
mit niemandem sonst. Auf Ihrem Gerät bewahrt sie die öffentlichen Schlüssel auf, mit
denen Codes geprüft werden; die Anmeldung bewahrt UltraAccount auf. Die Kamera nutzt
sie nur, während Sie einen Code lesen, und sie behält und sendet kein Bild davon: Ein
Code wird auf Ihrem Gerät geprüft. Das Bild Ihres Dokuments liegt nur im
Arbeitsspeicher, bis Sie es senden.

## 6. Was wir nicht tun

- Keine Gesichtserkennung und keine Entscheidung durch ein Programm (Art. 22 DSGVO).
- Keine Kopie eines Ausweisdokuments, die die Entscheidung überdauert, und keine
  Dokumentnummer.
- Kein „Nein“ an einen Dienst: Ihm wird etwas mitgeteilt oder nichts.
- Keine Telemetrie und keine Analysewerkzeuge auf den Seiten von UltraVerify.

## 7. Ihre Rechte

Nach der DSGVO haben Sie das Recht auf Auskunft (Art. 15), Berichtigung (Art. 16),
Löschung (Art. 17), Einschränkung der Verarbeitung (Art. 18) und
Datenübertragbarkeit (Art. 20).

**Widerspruchsrecht (Art. 21 DSGVO): Soweit wir Daten auf Grundlage unserer
berechtigten Interessen verarbeiten, können Sie aus Gründen, die sich aus Ihrer
besonderen Situation ergeben, jederzeit widersprechen.**

- **Ihre Identitätsprüfung** löschen Sie selbst auf der Seite von UltraVerify unter
  *Your identity*. Ihr Name und Ihr Geburtstag werden sofort gelöscht und mit ihnen
  die Notizen unserer Mitarbeitenden. Sie handeln dann für keine Organisation mehr,
  und eine, für die sonst niemand handelt, ist nicht mehr bestätigt.
- **Was einem Dienst mitgeteilt wird**, beenden Sie auf der Seite von UltraVerify
  oder in der Anwendung unter *Who was told*. Was ihm vorher mitgeteilt wurde, hat
  er möglicherweise noch: Fragen Sie ihn.
- **Alles**, was UltraVerify über Sie aufbewahrt, geht mit der Löschung Ihres
  ULTRA-OS-Kontos. Der Eintrag einer Organisation, für die noch jemand anderes
  handelt, bleibt, und im Protokoll die Nummer, die Ihr Konto hatte.
- **Eine Ablehnung** hat einen Grund, und Sie können ihr einmal widersprechen; dann
  entscheidet eine andere Person aus unserem Team.
- Für alles andere schreiben Sie an [privacy@ultraos.eu]. Wir antworten innerhalb
  eines Monats.

Sie können sich bei einer Aufsichtsbehörde beschweren (Art. 77 DSGVO), zum Beispiel an
Ihrem Wohnort. Für uns zuständig ist die oder der Landesbeauftragte für Datenschutz
und Informationsfreiheit Nordrhein-Westfalen, Kavalleriestraße 2–4, 40213 Düsseldorf.

Sicherungen unserer Datenbanken können gelöschte Daten enthalten, bis sie ersetzt
werden, spätestens nach [Frist].

## 8. Kinder

UltraVerify prüft in dieser Fassung niemanden unter 16 Jahren. Ist das Dokument das
einer jüngeren Person, wird nichts aufgeschrieben. Niemand unter 18 Jahren hat das
Zeichen neben dem Namen, und kein Dienst erfährt von uns, dass jemand jünger ist, als
er gefragt hat. [Einwilligung von Personen unter 18 - bestätigen, Art. 8 DSGVO]

## 9. Änderungen dieser Erklärung

Wir passen diese Erklärung an, wenn sich die Datenflüsse von UltraVerify ändern.
Version und Datum am Anfang kennzeichnen den aktuellen Text; frühere Fassungen sind im
Quellcode-Archiv des Projekts verfügbar.
