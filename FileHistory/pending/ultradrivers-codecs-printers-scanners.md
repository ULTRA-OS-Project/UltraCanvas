## Apps/UltraDrivers/engine/PrinterList.cpp
## Apps/UltraDrivers/engine/PrinterList.h
New: OpenPrinting's list of printers (foomatic-db) joined with the drivers CUPS has, the search in it, and how a page gets to a printer

## Apps/UltraDrivers/engine/Devices.cpp
A connected printer says its languages and its way of printing; names of OpenPrinting's and HP's files are matched without their additions; drivers whose program is gone (hpijs) are left out; CUPS and apt are asked side by side

## Apps/UltraDrivers/ui/UltraDriversWindow.cpp
## Apps/UltraDrivers/main.cpp
Page Find a driver (--find) with a search field; Sound files is now Audio (--audio)

## Apps/UltraDrivers/engine/DriverlessList.cpp
## Apps/UltraDrivers/engine/DriverlessList.h
New: OpenPrinting's list of printers that need no driver, fetched from its website once a month at most and kept in the cache

## Apps/UltraDrivers/engine/Devices.cpp
Where CUPS is installed but not running, a printer says so instead of 'no driver known'
