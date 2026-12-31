# scripts/package-ultracanvasstart.sh

- **1.5.0** the read-me names the processor the archive is for
- **1.4.0** THIRD_PARTY_LICENSES.md in the archive
- **1.3.0** the Windows DLL closure is read by scripts/pe_imports.py in one process, not by a loop of objdump per DLL, and a closure of zero DLLs is an error
- **1.2.0** the Windows package takes the console companion (UltraCanvasStart.com) along
- **1.1.0** the Linux archive is xz
