# UltraCanvas/include/UltraCanvasRadio.h

- **1.7.0** (2026-11-15) one string is the identifier, as on every element (it was the label's text)
- **1.6.0** RadioVisualStyle::FromTheme, ApplyTheme: the radio follows the theme; a SetVisualStyle by hand stops the following
- **1.5.0** AddRadioButton adopts a radio that is already checked
- **1.4.0** a radio button to screen readers, selected by its action
- **1.3.0** the group's onChecked handler holds its radio raw (it kept the radio alive forever) and is taken back when the group goes or the radio leaves it
- **1.2.0**
