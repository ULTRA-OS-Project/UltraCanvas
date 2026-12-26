- **`UCAudioStreamDecoder` decodes MP3 as it comes in.** `UCAudio` needs the
  whole file; the new class (`UltraCanvasAudio.h`) pulls the bytes of a stream
  that never ends through a function and gives float samples for
  `UltraCanvasAudioPlayer`'s sink, which is what an internet radio needs.
- **UltraNet: a proxy's answer is no longer taken for the server's.** For an
  `https://` address behind a web proxy, `UltraNetHttpRequest::onHeaders` fired
  for the "200" with which the proxy opens the tunnel and then not for the
  server's own answer: a caller saw no content type, no length and never the
  server's error, and the proxy's headers stood among the response's.
