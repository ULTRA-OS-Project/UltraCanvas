- **The download and upload icons change colour while data moves**: Download
  blue, Upload orange, the bar's own white (black in the light theme) when
  nothing moves, in place of the yellow dot. The dot is still there to
  choose: *Desktop > Traffic icons* in UOS-Settings (`trafficIconColors`).
- **A traffic panel on the download and upload icons.** A click on either
  now opens a small panel instead of starting UltraNetMonitor: the download
  and upload rate now, under each how much was downloaded or uploaded in
  the time shown, and a graph of both over the last 15 minutes, 30
  minutes, 60 minutes or 2 hours - the span is chosen on the panel and
  remembered (`trafficMinutes` in `desktop.json`). The graph is drawn from
  the readings the desktop takes every two seconds, so it begins where the
  desktop started. **Network monitor...** on the panel opens UltraNetMonitor
  as the click did before. In the *One panel with labels* layout the two
  icons are one row that says both rates ("↓ 1.2 MB/s   ↑ 14 KB/s") and
  opens the same panel.
