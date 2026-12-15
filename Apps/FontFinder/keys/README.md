# Trusted signing keys

The public keys FontFinder trusts out of the box, one per `*.pub` file, as
64 hex digits on the first line. The build compiles every one into the
program through the generated `FontFinderBuiltin.h`, so a fresh install
checks the font list against them with nothing fetched. The font list
(`catalog.json`) is signed by the mirror builder (`Server/FontMirror`,
`python3 -m fontmirror keygen` makes the pair and prints the public half).

There is no production key yet: the mirror has not been published
(`Server/FontMirror/README.md`, *Publishing*). Until its key is committed
here, FontFinder trusts nothing and says so; for a test mirror, start it with
`--trust-key <hex>` beside `--mirror <folder or URL>`.

A second publishing machine adds a second file. A key is retired by
deleting its file and releasing FontFinder without it: a catalogue cannot
remove a compiled-in key.
