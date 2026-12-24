- **The portable Linux package can put its programs into the application menu.**
  Run `./add-to-menu.sh` in the unpacked folder once: every program then has its
  entry and icon in the menu, for you alone, and `./add-to-menu.sh --remove`
  takes them out. Run it again after moving the folder or unpacking a newer
  version. Programs already in the menu from elsewhere are left alone.
  - `package-linux.sh` refuses to package a program without a desktop entry;
    the demo (UltraCanvasDemo) has one now.
  - `scripts/package-store-app.sh` puts the application's desktop entry into its
    Linux package, for UltraStore's menu entry.
- **Desktop entries with escaped characters are read correctly**
  (`ReadDesktopEntry`): a program in a folder with a `$` or a quote in its name
  starts, and so does AnchorPoint Receive, whose command is a line of shell.
