- **Wayland: a desktop's menus, panels and tooltips are where they belong, whole,
  and end the program no more.** All three are windows of a desktop on the layer
  shell (UltraDesktop on labwc):
  - They were moved aside by the room the desktop's own bars had reserved - 52 px
    down under a strip along the top, so a menu opened at the screen's foot was
    cut off by it. They ask for exclusive zone -1 now, and their place counts
    from the screen's corner.
  - A menu could stay one pixel high, which is the size it is made with before
    its items are measured: the compositor was not told that it had grown, and
    its next configure took the size back. `SetWindowSize` tells it.
  - Hiding one - a tooltip, as the pointer leaves an icon - could end the whole
    desktop with "wrong configure serial": labwc configures a layer surface once
    more as it is unmapped, and the answer came too late. A hidden one has no
    role on the screen any more; showing it gives it a new one.
