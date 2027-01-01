# UltraCanvas/core/UltraCanvasSupportedFormats.cpp

- **1.7.3** (2026-12-29) GetAllButAudio
- **1.7.2** the audio formats are listed only for a question about audio: what the system decodes is asked for them, which starts its media framework
- **1.7.1** a plugin's save-only extension that the detector does not know (.epsf, .web) is of the plugin's family, not a Bitmap one: a build without the EPS and XAR readers offered them in UltraPaint's Save as image types
- **1.7.0** PowerPoint 97-2003 presentations (.ppt, .pps) and templates (.pot), read only
- **1.6.0** templates as types of their own: .ott, .dotx and .dotm (read), .ots, .xltx and .xltm (read); .potx / .potm and .otp leave the PowerPoint and OpenDocument presentation rows for template rows of their own
- **1.5.0** OpenDocument presentations (.odp, .otp, .fodp); PowerPoint lists .ppsm and .potm, which its reader always took
- **1.4.0** LayeredImage: *.ucd (UCD 2.1 layered image) and *.ucraster
- **1.3.0** a bitmap's canLoad asks whether it can decode (no HEIC without libheif's HEVC decoder, no AVIF without its AV1 one)
- **1.2.0** a bitmap's canSave asks whether it can encode (no AVIF / HEIC without libheif's encoder); ICO and QOI name the framework's own plugins
- **1.1.0**
