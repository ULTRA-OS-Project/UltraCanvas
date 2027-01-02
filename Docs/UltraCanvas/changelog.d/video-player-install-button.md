- **The video player can lead to the missing decoder.** Where it says which
  decoder this computer lacks, an Install button opens UltraDrivers, the new
  program for codecs and for printer and scanner drivers (Linux, where that
  program is installed). `UltraCanvasVideoPlayerElement::OffersInstall` says
  whether the button is there.
  - `CheckMediaFormats` lists the kinds of video and sound file this computer
    plays and the decoders missing for the others (Linux; empty elsewhere).
- **`RunProcessCaptured`: a program that ends with exit code 127 ran.** On Linux
  and macOS it was reported as "not found, or not executable" and what it said
  was lost - pkexec ends so after a wrong password. Only a program that could
  not be started is reported as that now.
