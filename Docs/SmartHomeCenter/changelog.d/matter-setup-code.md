- **Matter devices can be added.** *Add device* asks for a Matter device's
  setup code (the 11 or 21 digits on it or its box, or the text under its QR
  code); leaving it empty searches with the radios as before. Added from the
  demo home, the device goes into this computer's own Matter fabric and
  SmartHome Center opens the real home with it the next time it starts.
- **Matter and Thread rows say what they are waiting for.** In the radio
  list on the first run and in Settings, Matter reads "No devices yet" until
  one is added and Thread "No border router found" until one answers on the
  network, instead of "Needs the Matter SDK" and "Needs OpenThread".
- **The demo home still opens when nothing real is there.** Matter needs no
  adapter, so it would always start; it counts as the home's radio only once
  it has a device.
