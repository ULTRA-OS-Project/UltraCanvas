- **The filer's Extras submenu carries icons.** Share, Attributes, Copy path
  and Access in `UltraCanvasFilerWidget`'s context menu now have line icons
  (new `share.svg`, `attributes.svg`, `copy-path.svg`, `access.svg` in
  `media/icons/menu/`, beside eleven more for the host's tail of the
  submenu), so the submenu lines up like every other entry of the menu.
- **`scripts/check_menu_icons.py`**, run by the source checks: every icon a
  `MenuIconPath("…")` call or the filer menu's `addAction(Tr("…"), "….svg")`
  names is a file of `media/icons/menu/` - a path to no file draws nothing,
  silently. Its tests (`scripts/tests/test_check_menu_icons.py`) also hold
  that each Extras entry is built with an icon.
