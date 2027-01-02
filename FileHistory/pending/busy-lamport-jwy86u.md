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

## UltraCanvas/Plugins/Documents/OCR/src/OCRPagePreparation.h
## UltraCanvas/Plugins/Documents/OCR/src/OCRPagePreparation.cpp
New: straightens a page, takes a shadow off it and removes specks before it is read, each only where it is found

## UltraCanvas/Plugins/Documents/OCR/src/TesseractOCREngine.h
## UltraCanvas/Plugins/Documents/OCR/src/TesseractOCREngine.cpp
## UltraCanvas/Plugins/Documents/OCR/include/UltraCanvasOCRPlugin.h
OCRConfig::preprocess does what it says (nothing read it), and OCRLine::baselineAngleDeg is filled

## UltraCanvas/include/UltraCanvasRasterDocument.h
## UltraCanvas/core/UltraCanvasRasterDocument.cpp
A file's dots per inch and ICC profile are kept from opening to saving, in pictures and in *.ucraster

## UltraCanvas/include/PixelFX/PixelFX.h
## UltraCanvas/PixelFX/PixelFX.cpp
PFXImage::FromMemoryCopy(): an image with pixels of its own. A protected PDF's page on a libvips older than 8.13 uses it; it pointed at freed memory

## UltraCanvas/core/UltraCanvasRasterLayer.cpp
ToPixelFX() really copies the pixels, as its header says: the picture changed with the layer and dangled after it

## UltraCanvas/include/PixelFX/PixelFX.h
## UltraCanvas/PixelFX/PixelFXPage.cpp
Page::Straighten() can leave the corners transparent, for a picture with an alpha band

## UltraCanvas/include/UltraCanvasRasterDocument.h
## UltraCanvas/core/UltraCanvasRasterDocument.cpp
FindSkew() and Straighten(): a page turned upright with all its layers; a *.ucd keeps the resolution and the colour profile after its layer stack

## UltraCanvas/include/UltraCanvasUCDContainer.h
Files are written as UCD 2.3

## Apps/UltraPaint/UltraPaintWindow.h
## Apps/UltraPaint/UltraPaintWindow.cpp
Image > Straighten, in the menu and with the Crop tool

## UltraCanvas/include/UltraCanvasRasterDocument.h
## UltraCanvas/core/UltraCanvasRasterDocument.cpp
Listener::aboutToChange and AboutToChange(): told before anything is changed, copied for undo or read, so a preview in a layer's pixels can be taken out first

## Apps/UltraPaint/UltraPaintTools.cpp
## Apps/UltraPaint/UltraPaintWindow.cpp
## Apps/UltraPaint/UltraPaintWindow.h
An adjustment or filter being tried out is taken out of the layer before any change, save or export, and shown again after it

## Tests/RasterEditingTest.cpp
TestNothingTriedOutIsKept: 24 kinds of change with a preview in the layer
