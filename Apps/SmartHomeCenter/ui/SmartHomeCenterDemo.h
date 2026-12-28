// Apps/SmartHomeCenter/ui/SmartHomeCenterDemo.h
// What the demo home starts with besides its devices: four scenes and five
// automations, by device name, and a place (Berlin) for sunrise and sunset.
// The window and the command line both call it, so --scene finds "Good
// night" whether or not the window has ever run. No UI types.
//
// The demo home reads in the reader's language: its devices, rooms, scenes
// and automations are given the current language's names each time it
// opens - those still called what the demo called them, in any language;
// a name the person chose is theirs and stays. Its English names find them
// in every language (FindDemoDevice, FindDemoScene), so a script that says
// --select "Hallway motion" works on a German desktop too.
// Version: 0.4.0 - DemoDeviceText: the simulated devices' settings and other apps in the reader's language
// Version: 0.3.0 - LocaliseDemoHome, FindDemoDevice, FindDemoScene
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <string>

namespace SmartHomeCenter {

extern const char* const kSceneMorning;
extern const char* const kSceneEvening;
extern const char* const kSceneAway;
extern const char* const kSceneNight;

// Adds the demo scenes when the home has none, the demo automations when it
// has none, and a location when there is none - so what the person changed
// or deleted stays so. Call after the store has opened.
void SeedDemoHome();

// The demo's names in the current language (SeedDemoHome ends with it).
void LocaliseDemoHome();

// The demo device or scene a name is the demo's for, in English or any
// language the program has, not minding case; empty when none is.
std::string FindDemoDevice(const std::string& name);
std::string FindDemoScene(const std::string& name);

// What a simulated device says of itself (a setting's name and help, the
// other app it is shared with) in the current language; anything else as
// it is.
std::string DemoDeviceText(const std::string& text);

} // namespace SmartHomeCenter
