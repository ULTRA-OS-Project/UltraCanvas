- **UltraCanvasHardwareInfo: the memory installed, apart from what the system can
  use.** `MemoryInfo::installedBytes` is what the modules add up to
  (`GetPhysicallyInstalledSystemMemory` on Windows, `hw.memsize` on macOS, the
  device manager's database on Linux, which needs no root); `totalBytes` stays what the system can
  use. The report's *Installed* row showed `totalBytes`, which on a machine with
  built-in graphics is gigabytes less than what is in it: the rows are now
  *Installed*, *Usable* and *Reserved for hardware*, and *Usable* alone where the
  installed memory is not known. The JSON has `installedBytes`.
- **Windows: the memory modules, slots and chassis type were missing** on every
  machine whose firmware table has a record without strings before them, which is
  usual. Such a record ends in two zero bytes; only one was skipped, so every
  record behind it was read a byte off. The parser is shared now
  (`HardwareInfoBackend::ParseSmbiosTable`) and tested.
- **`UltraCanvasHardwareInfo::ListProcessMemory` and `GroupProcessMemory`**: the
  memory each running process holds, and the same by application, on Linux,
  Windows and macOS.
- **Linux: the memory modules and slots without root.** The firmware's records
  are for the administrator only, so everybody else saw no modules and no
  installed memory. Both come from the device manager's database now
  (`/run/udev/data/+dmi:id`, systemd 248 or later) when the records themselves
  cannot be read.
