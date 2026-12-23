// include/UltraScript/UltraScriptInterface.h
// The windows of an application as objects of UltraScript: what a script of
// another program finds in every UltraCanvas application, whether it says
// anything about itself or not.
//
//     const paint = application("UltraPaint");
//     paint.window().choose("Image", "Resize...");
//     const dialog = paint.window("Resize Image");
//     dialog.field("Width").value = 800;
//     dialog.button("OK").click();
//
// It stands on what the elements tell assistive technology
// (UltraCanvasAccessibility.h): a button is found by the name a screen reader
// says, and clicked as one would - so an element that can be reached there can
// be scripted, and SetAccessibleName() is what makes an icon button both. An
// element's identifier finds it too, in every language of the application;
// the entries of a menu likewise by their command ids.
//
// Nothing a person could not do: an element that is hidden or switched off,
// or behind an open dialog, is not clicked, and what is in a password field is
// not told.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraScript/UltraScriptExchange.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraCanvas {

struct UltraScriptInterfaceOptions {
    std::string version;                                     // the application's
    // Runs something once the event that is handled now is done with
    // (UltraCanvasApplicationBase::PostToUIThread): a click must not hold up
    // the script that asked for it, whatever dialog it opens.
    std::function<void(std::function<void()>)> post;
    std::function<void()> activate;                          // brings the application to the front
    std::function<void(const std::vector<std::string>&)> open;       // opens files; empty where it opens none
};

// Gives `program` the names name, version, windows, window(), activate() and
// open().
void AddUltraScriptInterface(UltraScriptProgramObject& program, const UltraScriptInterfaceOptions& options);

// Whether `object` is one of these - the program itself, a window, an element
// - and not of what the application adds.
bool IsUltraScriptInterface(const IUltraScriptable& object);

// What application(...) and the objects behind it can do, for the reference
// and for writing a script in another syntax.
void DescribeUltraScriptInterface(UltraScriptEnvironment& names);

} // namespace UltraCanvas
