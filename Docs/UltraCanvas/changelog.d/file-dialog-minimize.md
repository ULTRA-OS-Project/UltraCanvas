- **The file dialog has a minimize button; a fixed-size dialog has none.**
  The file dialog's title bar now has minimize beside maximize (restored from
  the taskbar or the Dock). On Windows a `WindowType::Dialog` window gets the
  minimize and maximize boxes only when it is `resizable`, as on macOS: since
  0.9.625 every dialog made from a plain `WindowConfig` - whose `minimizable`
  and `maximizable` default to on - had both, fixed-size ones included
  (UltraFiler's modal settings sub-dialog, the demo app's About box).
