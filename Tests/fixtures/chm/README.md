# CHM fixture

`sample.chm` is a Compiled HTML Help file for `VirtualFSBridgeChmTest`
(`UltraCanvasVirtualFSBridge::ReadFromCHM`). It was compiled with Free
Pascal's `chmcmd` 3.2.2 (Debian package `fp-utils`), not with Microsoft's HTML
Help Workshop, from three files:

| Entry | Content |
|---|---|
| `/index.html` | 183 bytes, a heading and a link |
| `/topics/second.html` | 112,423 bytes: 1,500 numbered paragraphs, so the LZX section spans more than one reset interval |
| `/topics/note.txt` | `plain text, no markup` and a line feed |

One byte was changed after compiling. A CHM header carries two GUIDs,
`7C01FD10-7BAA-11D0-9E0C-00A0C922E6EC` and the same with `7C01FD11`; `chmcmd`
writes `...10` twice. 7-Zip does not look, but libmspack checks both and
refuses the file ("bad signature"), so byte 0x28 was set from `10` to `11`,
which is what HTML Help Workshop writes there:

```sh
printf '\x11' | dd of=sample.chm bs=1 seek=40 conv=notrunc
```

The test knows the first and the last by their text and the second by its
size and an FNV-1a hash, so the sources are not kept here. To make the file
again, write the three files, an `.hhp` project naming them under `[FILES]`
with `Compiled file=sample.chm`, and run `chmcmd` on it; `second.html` is
```
<html><head><title>Second page</title></head><body><h1>Second page</h1>
<p>Line NNNN: the quick brown fox jumps over the lazy dog, (NNNN*7919 mod 10007) times.</p>   (0000 to 1499)
</body></html>
```
one line each, ending in a line feed.
