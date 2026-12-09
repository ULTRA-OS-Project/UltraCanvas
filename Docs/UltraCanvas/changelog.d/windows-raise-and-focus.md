- **`RaiseAndFocus` on Windows brings the window up even when Windows will
  not give the program the foreground.** It called `SetForegroundWindow`
  and `SetFocus` and nothing else: a minimised window was activated on the
  taskbar and stayed minimised, and a program without the last input (a key
  caught by a low-level hook, a window closed and the activation gone
  elsewhere) was refused and its window stayed where it was - under other
  windows, for UltraDesktop's Apps window under the desktop. It now
  restores a minimised window, puts it on top of the others
  (`SetWindowPos(HWND_TOP)`, never a `WindowType::Desktop` window, which
  stays at the bottom), and when `SetForegroundWindow` is refused asks
  again with its thread's input attached to the foreground window's thread
  (`UltraCanvasWindowsWindow.cpp`).
