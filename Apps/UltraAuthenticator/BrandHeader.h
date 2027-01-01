// Apps/UltraAuthenticator/BrandHeader.h
// The app logo, centred, with the app's name in small type beneath it.
//
// Shown at the top of the two screens the app opens on — the first-launch
// NewVaultDialog and the LockScreenDialog — so the password prompt a user
// meets first is recognisably this app's and not some other program's. It is
// the same media/appicon/UltraAuthenticator.png the window and taskbar use.
//
// Version: 0.3.0 - a piece of a form (FormDialog.h), with no place of its own
// Version: 0.2.0 - the colours follow the look (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef AUTHENTICATOR_BRANDHEADER_H
#define AUTHENTICATOR_BRANDHEADER_H

#include "FormDialog.h"

#include "UltraCanvasImageElement.h"
#include "UltraCanvasUtils.h"

#include <memory>
#include <string>

namespace UltraCanvas {
namespace Authenticator {

constexpr long kBrandLogoSize = 56;

// The logo and the name, centred, for the top of a form.
inline std::shared_ptr<UltraCanvasContainer> BrandHeader(const std::string& idPrefix) {
    auto header = Form::Column(idPrefix + "-brand", 4);
    header->layout.SetFlexAlignItems(CSSLayout::AlignItems::Center);

    auto logo = std::make_shared<UltraCanvasImageElement>(idPrefix + "-logo", 0, 0, kBrandLogoSize, kBrandLogoSize);
    logo->LoadFromFile(
        NormalizePath(GetResourcesDir() + "media/appicon/UltraAuthenticator.png"));
    logo->SetFitMode(ImageFitMode::Contain);
    logo->layoutItem.SetFlexShrink(0);
    header->AddChild(logo);

    header->AddChild(Form::Text(idPrefix + "-appname", "UltraAuthenticator", Theme::kSizeSmall, Theme::TextMuted));
    return header;
}

} // namespace Authenticator
} // namespace UltraCanvas

#endif // AUTHENTICATOR_BRANDHEADER_H
