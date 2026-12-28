// Apps/UltraPaint/UltraPaintSettingsDialog.h
// UltraPaint's settings window (Edit > Settings...): a tree of settings
// pages on the left - Display > Mouse pointer magnification glass,
// Display > Tab style, Display > Tool palette and Display > Theme - and the
// selected page on the right. A change applies to the running editor at once
// through onChanged and is saved right away; the window has only a Close
// button. Built out of framework elements like the other dialogs and
// shown through UltraPaintWindow::ShowDialog.
// Version: 1.4.0 - Display > Tab style: the designs of the image tabs, each shown by an example
// Version: 1.3.0 - the magnification glass: 5x and 6x beside 2x, 3x and 4x
// Version: 1.2.0 - Display > Theme: System, Light or Dark for UltraPaint alone
// Version: 1.1.0 - Display > Tool palette: an adaptive or a static toolbar
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraPaintSettings.h"

#include "UltraCanvasWindow.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasGalleryPicker.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasRadio.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasLabel.h"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraPaintSettingsDialog : public UltraCanvasWindow {
public:
    // `settings` must outlive the window; it is written on every change.
    explicit UltraPaintSettingsDialog(UltraPaintSettings* settings);

    // After every change, once the settings hold the new value and before
    // they are saved: the host re-applies them to its widgets.
    std::function<void()> onChanged;

private:
    std::shared_ptr<UltraCanvasContainer> BuildMagnifierPage();
    std::shared_ptr<UltraCanvasContainer> BuildPalettePage();
    std::shared_ptr<UltraCanvasContainer> BuildTabStylePage();
    std::shared_ptr<UltraCanvasContainer> BuildThemePage();
    void ShowPage(const std::string& pageId);
    void UpdateMagnifierControls();
    void UpdatePaletteControls();
    void UpdateTabStyleControls();
    void UpdateThemeControls();
    void Changed();

    UltraPaintSettings* settings;
    // Set while the controls are pushed to the settings' values, so the
    // change handlers that fires do not write and save them once more.
    bool syncing = false;

    std::shared_ptr<UltraCanvasTreeView>  tree;
    std::shared_ptr<UltraCanvasContainer> pageArea;
    std::map<std::string, std::shared_ptr<UltraCanvasContainer>> pages;
    // The page shown: Restore defaults restores its settings.
    std::string currentPage;

    // Display > Mouse pointer magnification glass
    std::shared_ptr<UltraCanvasCheckbox> magnifierBox;
    // One a factor, kMinMagnifierFactor first: 2x, 3x, 4x, 5x, 6x
    std::vector<std::shared_ptr<UltraCanvasRadio>> factorRadios;
    UltraCanvasRadioGroup                factorGroup;
    std::shared_ptr<UltraCanvasSlider>   sizeSlider;
    std::shared_ptr<UltraCanvasLabel>    sizeValue;

    // Display > Tool palette
    std::shared_ptr<UltraCanvasRadio>    adaptiveRadio, staticRadio;
    UltraCanvasRadioGroup                paletteGroup;

    // Display > Tab style: a gallery of the designs
    std::shared_ptr<UltraCanvasGalleryPicker> tabDesigns;

    // Display > Theme: System, Light, Dark - the look of UltraPaint alone
    std::shared_ptr<UltraCanvasRadio>    themeRadios[3];
    UltraCanvasRadioGroup                themeGroup;
};

} // namespace UltraCanvas
