- **A picture opened full size closes with the page or tab it came from.** The
  lightbox (`UltraCanvasImageViewer`, which a click on a picture in a text area
  opens) left its window up when it was destroyed, and *Escape* there crashed the
  program: a Markdown tab closed in Texter, another page chosen in the demo.
- **A slide show closes with the tab that started it.** Let go of during the show,
  `SlideShowWindows` left its full-screen window up, which no key closed any more.
  A settings window (`SettingsPageKit::UltraCanvasSettingsWindow`) let go of while
  it is open closes too, instead of calling its freed owner when it is closed.
- **The answer to a dialog no longer reaches an element that is gone.** The audio
  and video players and recorders, the media viewer, the localisation editor, the
  script window, the document navigator's comments and the file display's questions
  called the freed element when it was removed with its dialog open. The file
  display's question closes with the display.
- **A closed window gets no more events.** Those still queued for it when it closed
  were delivered until the end of the event loop's turn, to handlers whose owner
  may have gone with it.
- Demo: the video, music and media windows of the *Album* page close with the page;
  *Escape* in one of several source windows closes that one, not the last one
  opened, where the second *Escape* crashed; the file dialogs of the *WYSIWYG* page
  may be answered after the page was left.
