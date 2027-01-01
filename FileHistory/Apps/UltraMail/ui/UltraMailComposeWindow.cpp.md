# Apps/UltraMail/ui/UltraMailComposeWindow.cpp

- **0.19.0** (2026-12-28) a cloud link that ends says until when it works
- **0.18.0** every text goes through Tr; captions as wide as their widest word
- **0.17.0** the subject line is spell checked too
- **0.16.0** spell checking: the Spelling button, suggestions on a right click; AllowClose asks whether to keep an unsent message
- **0.15.0** the formatted body is a white page in either look (Theme::StyleMessagePaper); the attachments column follows a change of the look
- **0.14.0** the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (UltraMailTheme.h)
- **0.13.0** Send, the attach buttons and Cancel on top; every formatting tool in one row; Font and Size show the text at the cursor; the attachments under the body or in a column at its right (SetAttachmentsRight)
- **0.12.0** the formatting tools and the body share one framed card (the tools on a tinted strip on top); Send, Attach file and Cloud link carry icons, Plain text | Formatted too
- **0.11.1** the body editor shows no missing-fonts notice
- **0.11.0** a recipient suggestion's right-click menu: Edit contact, Delete address, Set as SPAM
- **0.10.1** the cloud link picker gets the shared cloud service
- **0.10.0** To / Cc / Bcc complete names and addresses from the address book
- **0.9.0** a Bcc toggle beside Cc shows the Bcc row; a draft with blind copies (a mailto: link's bcc) opens with it shown, so none is sent without being seen
- **0.8.0** Quote + / Quote − in the formatting toolbar
- **0.7.0** one view per compose window: what answers after the window closed holds the view weakly
- **0.6.0** the full formatting toolbar (UltraMailFormatBar) and the Plain text | Formatted switch
- **0.5.0** a formatted draft is edited in a rich text editor with a B / I / U / list row
- **0.4.0** flex layout that follows the window: label · input rows, a body that takes the remaining height, an attachment row shown only while there are attachments, and a bottom toolbar (Send primary, Attach…, Cancel on the right).
