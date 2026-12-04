- **HTML import rounded a font size to the half point.** 9 px became 7 pt
  instead of 6.75 pt, and `ToHTML` wrote it back as 7 pt (9.33 px), so a
  small size crept up with every UltraPress text edit. A pixel size is now
  kept to the hundredth of a point, as letter-spacing already was.
