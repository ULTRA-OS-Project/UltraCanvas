# Apps/UltraMail/ui/UltraMailTheme.h

- **0.12.1** (2027-01-01) the corners are the theme's
- **0.12.0** (2026-12-28) every language fits: FitCaptions (the captions of a form as wide as the widest), FitWrapped and FitDialogHeader (a text as tall as its lines, and by how much its dialog grows); a dialog's title wraps
- **0.11.0** Done / OnDone and DoneButton: the green a copy button flashes once it has copied (UltraFiler's icon menu green, the theme's "filer.icon-menu-done")
- **0.10.0** ToolButtonOn and RestyleButton: a tool button switched on (the filter funnel)
- **0.9.1** MakeDialogHeader: the explaining text starts at the top of its box; centred, a text wrapped taller than its box spilled up over the bold title
- **0.9.0** the look follows a change of the theme while UltraMail is open: Role (a colour function), Follow / ReapplyLook (every element styled through here is styled again from the new theme), SetFill / SetInk / SetFrame; the cards, fields, buttons and segmented controls take every colour from the theme (the card group box, the field's face, the text on the accent and on the danger fill, the disabled fills); Mix, InkOn
- **0.8.0** the colours and type sizes are the framework theme's roles and text roles, read as functions (PageBackground(), TextPrimary(), SizeBody() ...): a dark desktop gives a dark UltraMail (T6 of the host theme proposal)
- **0.7.0** UltraMail's line icons (media/icons/ultramail/): MailIcon, SetButtonIcon, the flat ToolButton / MakeToolButton of the formatting bar, MakeToolSeparator, and MakeDialogHeader (an icon tile, a title and a line of text on top of a dialog)
- **0.6.0** the page, card, card caption and list-row colours are the framework's (Colors::SectionPage / SectionCard* / ListRow*, GroupBoxVisualStyle:: SectionCard), shared with UltraPaint
- **0.5.0** ClickSurface::PassPointerThroughContent: a click on the surface's text and icons reaches the surface
- **0.4.0** StyleSegmented (the signature editor, the compose window)
- **0.3.0** sender-badge colours (kTrust*) and the badge metric
