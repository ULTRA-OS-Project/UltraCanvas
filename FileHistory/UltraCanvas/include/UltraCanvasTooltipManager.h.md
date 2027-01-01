# UltraCanvas/include/UltraCanvasTooltipManager.h

- **2.5.3** (2026-11-18) PointerLeftWindow: the tooltip of a window the pointer left, or that lost the focus, goes (and one waiting to be shown is not shown)
- **2.5.2** UpdateAndShowTooltip with no window shows nothing (it used to crash)
- **2.5.1** on macOS too
- **2.5.0** the tooltip is shown in a window of its own (WindowType::Tooltip), above every other window: SetUseOwnWindow / GetUseOwnWindow, GetTooltipWindow, ForgetWindow, WindowScaleChanged
- **1.2.0** SetStyle is the style every tooltip shown without one takes; GetStyle
- **2.1.1**
