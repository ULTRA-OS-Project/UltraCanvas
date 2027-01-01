# Apps/UltraCanvasStart/engine/StartSdk.h

- **0.6.0** SdkFitsSystem / SdkSystemWarning: the Linux SDK is for Ubuntu 22.04
- **0.5.0** an SDK is offered from the newest version that has this machine's archive (pub/LATEST-<OS>-<arch>) when the newest of all lacks it (SdkPlatformLatestUrl, SdkUpdateCheck::available, SdkVersionToOffer)
- **0.4.0** the update check: pub/LATEST names the newest version on the server (SdkLatestUrl, ParseLatestVersion, CheckSdkUpdate); SdkPrefixVersion reads an unpacked SDK's version; StartAppArchiveName / StartAppDownloadUrl for the matching UltraCanvasStart
- **0.3.0** DownloadSdk: the archive from start.ultraos.eu/pub, which CI's publish-sdk-website job fills, checked against its SHA256SUMS; SdkDownloadPage gone
- **0.2.0** the SDK is downloaded from the UltraOS download page in the browser; DownloadSdk and the direct asset URL are gone
- **0.1.0**
