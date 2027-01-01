# UltraCanvas/include/UltraCanvasVideoTimeline.h

- **1.9.0** (2026-12-30) the scrollbar is the theme's (VideoTimelineStyle::scrollbarStyle for the colour, the height and the element role)
- **1.8.0** a finger's drag on the timeline is the timeline's; it never scrolls the view around it
- **1.7.0** FromTheme takes the theme's families; the SetStyle rule and the constructor tail
- **1.6.0** MakeVideoTimelineDescriptor / RegisterVideoTimelineElement: the element in the element registry as "video-timeline", bundled or as a runtime module
- **1.5.0** filmstrips cover the whole clip at any zoom (time-aligned slots, only those in view)
- **1.4.0** the close-gap button: a |<- in each gap of a free track moves the clip after it left to close it
- **1.3.0** SetDropFeedback: the ring and the insertion marker of a drop the application carries, in one call; a DragLeave clears them
- **1.2.0** SetDropTargetClip: the clip an application-carried drop (an effect) would land on
- **1.1.0** ApplyTheme
- **1.0.0**
