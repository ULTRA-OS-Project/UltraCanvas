# Apps/UltraMail/engine/UltraMailThreatScan.h

- **0.15.1** advance-fee-fraud also reads the "fund placement" letter (a VIP's millions to be received and invested), a Reply-To at another domain and thanks for an answer never sent; kThreatRulesRevision 2026-12-17
- **0.15.0** ThreatFinding::detail and Summary in the reader's language; LinkHost (the host a link goes to); PlainLinkSpans: where the links of a line of plain text are, so the plain-text view can draw them as links
- **0.14.1** SenderLists::StableAddress / Bare: "no-reply-<code>@..." and "name+tag@..." are one sender
- **0.14.0** replies and forwards from strangers ("Re:", "Fw:", "WG:" ... from a sender the reader never wrote to; unsolicited-reply, only from strangers; its own switch, strangerReplies); a mailing list's post (ScanInput::listId) is not one; kThreatRulesRevision 2026-11-23
- **0.13.0** unsolicited SEO offers (seo-solicitation; its own switch, seoOffers), stronger as a "Re:" with no In-Reply-To / References; "seo" only in capitals, "SEO" (in lower case it is a name: Seo-yeon) (ScanInput::inReplyTo, references); FindingOnlyFromStrangers; kThreatRulesRevision 2026-11-18 03:00
- **0.12.0** links written "https:////host" or "https:\\host" are read the way the browser reads them (the host was lost, and every link rule with it), and told (link-disguised-address); counterfeit luxury goods - a Rolex for $250, "replica" bags (counterfeit-goods; its own switch, counterfeits); kThreatRulesRevision 2026-11-18
- **0.11.0** fake invoices: a web page attached (attachment-web-page), one that loads a script, sends a form or moves the browser on (attachment-active-page; ScanInput::attachedPages), and a display name's company whose own domain the mail gives while it came from another (sender-company-mismatch); kThreatRulesRevision 2026-10-27
- **0.10.0** loan-offer-fraud (a loan, credit or project funding offered by anyone but a proven bank; its own switch, loanOffers); kThreatRulesRevision 2026-10-21
- **0.9.0** SenderLists: senders the reader trusts (only the findings that catch a lie or a forgery count for them) and blocks (blocked-sender, their mail marked as spam)
- **0.8.0** link-domain-lookalike; look-alike letters of another script ("pаypal.com" in Cyrillic) in sender and link domains
- **0.7.0** look-alike sender domains (sender-domain-lookalike), letters in an agency's name (government-impersonation); ThreatScanOptions: each kind of warning can be switched off (Settings > Spam/scam warnings); ThreatFinding::score
- **0.6.0** romance scams (romance-scam: a stranger's love letter, with photos, from a free mailbox) and cryptocurrency (crypto-content on any crypto mail; crypto-wallet-secret, crypto-payment-demand, crypto-investment-lure); ScanInput::pictureNames; ThreatReport::Has / Codes, so the reading pane can name the scam
- **0.5.3** ExtractImageHosts reads the parsed page, its CSS through the HTMLReader's cascade
- **0.5.2** kThreatRulesRevision 2026-10-08: links and texts read through the HTMLReader module, so older verdicts are made again
- **0.5.0** mail authentication: the receiving server's (topmost) Authentication-Results header is parsed (ParseAuthenticationResults); a sender whose domain DMARC or an aligned DKIM signature proves (VerifiedSenderDomain) is not flagged for its mail service's tracking links, its reply address or its many link domains, and a proven registry brand not for asking to update account details; auth-failure only when DMARC fails, or nothing passes
- **0.4.0** plain text: mail addresses (mailto:) are links too
- **0.3.0** PlainLinkAt (the bare URL under the pointer in plain text)
- **0.2.0** borrowed-pictures rule; kThreatRulesRevision (re-scan older verdicts); ExtractImageHosts
