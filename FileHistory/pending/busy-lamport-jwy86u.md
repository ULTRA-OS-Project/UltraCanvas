## UltraCanvas/include/IODeviceManager/UltraCanvasIODeviceScannerTypes.h
## UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceScannerTypes.cpp
ScanProblem (feeder empty, paper jam, cover open, busy), brightness, contrast and threshold, the largest area per source, ScannedImage::encoded and To8Bit()

## UltraCanvas/include/IODeviceManager/UltraCanvasIODeviceScanner.h
## UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceScanner.cpp
DoEndScan() once per Scan()/ScanPages(), ScanStoppedBy() and GetLastScanProblem(); an area is trimmed to the chosen source

## UltraCanvas/include/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.h
## UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceScannerSaneNames.cpp
New: what SANE drivers call colour modes, sources and adjustments, without libsane

## UltraCanvas/OS/Linux/UltraCanvasLinuxIODeviceScanner.cpp
A feeder is read to its last page (sane_cancel only at the end), a refused setting is an error, jam, open cover and empty feeder are told apart, areas are read per source and rounded, not cut off

## UltraCanvas/include/IODeviceManager/UltraCanvasIODeviceManager.h
## UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceManager.cpp
SetDuplicateFilter(): one device that two backends find is listed once

## UltraCanvas/include/IODeviceManager/UltraCanvasIODeviceScannerESCLProtocol.h
## UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceScannerESCLProtocol.cpp
ScannerStatus is read; brightness, contrast and threshold; the area per source

## UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceScannerESCL.cpp
A scanner that is busy or still scanning is asked again, the reason for a stop is asked for, a run ends its job, and cancelling reaches a page being fetched

## UltraCanvas/include/IODeviceManager/UltraCanvasIODeviceScannerImage.h
## UltraCanvas/core/IODeviceManager/UltraCanvasIODeviceScannerImage.cpp
New: a scanned page as a pixmap or a PixelFX picture with its resolution

## UltraCanvas/PixelFX/PixelFXPage.cpp
## UltraCanvas/include/PixelFX/PixelFX.h
PixelFX::Page: FindSkew, Straighten, FindBounds and CropToBounds for scanned pages

## UltraCanvas/PixelFX/PixelFX.cpp
Resample::FindAngle measures the angle (it returned 0) and Deskew straightens by it
