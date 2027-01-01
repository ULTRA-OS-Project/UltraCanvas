# UltraCanvas/include/Plugins/Charts/UltraCanvasKanbanBoard.h

- **1.5.0** (2026-12-24) KanbanCard::link (the file or page a card stands for); onAddCard and onEditCard: the application's own dialog in place of the built-in editor; the clipboard's text pasted into the editor and a category's name; GetColumnButtonStyle, GetColumnCaption: a column as a button that looks like its header
- **1.4.0** onCardPointerMoved: every pointer move over a card, so a host can tell when the pointer comes to rest on one
- **1.3.0** onDeleteKey: the application decides what the Delete key does to a card
- **1.2.0** a card's picture beside its text (cardImagePlacement Left), centred titles, onContextMenu, onCardHoverChanged and a larger preview of a card over the board (ShowCardPreview)
- **1.1.0** a picture on a card: cardImageProvider and the style's cardImageHeight (a file's thumbnail, a photo of a note)
- **1.0.1** default bodies mark unused parameters (void): no -Wunused-parameter
- **1.0.0**
