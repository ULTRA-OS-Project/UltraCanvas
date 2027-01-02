- **Texts written as `UltraCanvas::Tr("...")` are translated.**
  `extract_ui_strings.py` read only a bare `Tr(`, so 25 texts in SmartHome
  Center, ChatCube, UltraAI, UltraDBAdmin and PixelFX were in no catalogue and
  stayed English in every language. The script takes the qualified form too,
  and reads `UltraCanvas/PixelFX` and `UltraAI/ui`.
- PixelFX: the texts of a picture's metadata table (*No metadata.*, *Tag*) are
  translated.
