// Apps/UltraAdminShared/ui/AdminSignIn.h
// An operator signing in to one of the team's applications, with their
// account at the UltraStore portal and its second factor.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMIN_ADMINSIGNIN_H
#define ULTRAADMIN_ADMINSIGNIN_H

#include "ActionDialog.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraAdmin {

std::string RoleLabel(const std::string& role);                      // "Support"; several in words ("support, finance") each
std::string RolesText(const std::vector<std::string>& roles);        // "Support, Finance"

struct SignInFor {
    std::string application;      // "UltraAdminSupport"
    std::string intro;            // what the roles decide there
    bool ownService = false;      // UltraFeedback Admin: a feedback service under an address of its own, and its staff token
    std::string helpUrl;          // the guide's part on signing in
};

// `onSignedIn` gets the settings with the session in them; they are not saved here.
void SignIn(UltraCanvas::UltraCanvasWindowBase* parent, Async& async, const SignInFor& application, const UltraFeedback::AdminSettings& settings,
            std::function<void(const UltraFeedback::AdminSettings&)> onSignedIn);

} // namespace UltraAdmin

#endif // ULTRAADMIN_ADMINSIGNIN_H
