- **A pinch that starts on a button no longer clicks it.** The touch
  backends end the first finger's press when a second one lands, and every
  widget took that release for a click. The application now ends that press
  far outside, as it does for a drag that scrolls; a slider or a drawing
  surface (`ClaimsTouchDrag`) is let go where the first finger was - on iOS
  that release had carried the second finger's place. `TouchScrollTest`
  covers it.
