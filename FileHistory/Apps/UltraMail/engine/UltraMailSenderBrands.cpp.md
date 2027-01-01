# Apps/UltraMail/engine/UltraMailSenderBrands.cpp

- **0.6.0** every text goes through Tr
- **0.5.1** two-level suffixes of East and West Africa (co.tz, co.ke, com.gh ...), so "teamtrack.co.tz" is a domain of its own, not "co.tz"
- **0.5.0** DomainToUnicode (punycode, RFC 3492); names written in look-alike letters of another script (Homograph); a real name is padded with phishing words only, a misspelt one with ordinary words too
- **0.4.0** BrandImitatedByDomain: names padded with phishing words, misspelt names, a brand's own domain in front of another
- **0.3.1** the Russian, Ukrainian and Belarusian mailbox providers (i.ua, ukr.net, bk.ru, rambler.ru, ...) and foxmail.com are mailboxes
- **0.3.0** the table moves to UltraMailSenderBrandTable.cpp and grows to ~400 brands; indexed lookup; keyword-only claims; a mailbox-provider address in a display name claims nothing
- **0.2.0** dating services (Tinder, Bumble, Hinge, OkCupid, Parship)
- **0.1.0**
