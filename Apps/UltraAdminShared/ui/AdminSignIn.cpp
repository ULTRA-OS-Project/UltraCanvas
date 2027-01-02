// Apps/UltraAdminShared/ui/AdminSignIn.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "AdminSignIn.h"

#include "AdminPortal.h"

#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;
using UltraFeedback::AdminClient;
using UltraFeedback::AdminSettings;

namespace UltraAdmin {

std::string RoleLabel(const std::string& role) {
    if (const auto comma = role.find(", "); comma != std::string::npos) return RoleLabel(role.substr(0, comma)) + ", " + RoleLabel(role.substr(comma + 2));
    if (role == "admin") return Tr("Administrator");
    if (role == "support") return Tr("Support");
    if (role == "moderator") return Tr("Moderator");
    if (role == "reviewer") return Tr("Reviewer");
    if (role == "programmes") return Tr("Programmes");
    if (role == "finance") return Tr("Finance");
    if (role == "analyst") return Tr("Analyst");
    if (role == "verifier") return Tr("Verifier");
    if (role == "auditor") return Tr("Auditor");
    return role;
}

std::string RolesText(const std::vector<std::string>& roles) {
    std::string text;
    for (const std::string& role : roles) text += (text.empty() ? "" : ", ") + RoleLabel(role);
    return text;
}

void SignIn(UltraCanvasWindowBase* parent, Async& async, const SignInFor& application, const AdminSettings& settings,
            std::function<void(const AdminSettings&)> onSignedIn) {
    Action action;
    action.id = "si";
    action.title = TrF("Sign in to {0}", application.application);
    action.intro = application.intro;
    action.button = Tr("Sign in");
    action.fields = {
        {"email", Tr("Email"), FieldKind::Email, settings.email, {}, {}, {}},
        {"password", Tr("Password"), FieldKind::Password, {}, {}, {}, {}},
        {"code", Tr("Code"), FieldKind::Line, {}, Tr("From your authenticator app, or a recovery code"), {}, {}},
        {"store", Tr("Store"), FieldKind::Line, settings.signInUrl, {}, Tr("Name the address of the store."), {}},
    };
    if (!application.helpUrl.empty()) {
        action.helpText = Tr("Help with signing in");
        action.helpUrl = application.helpUrl;
    }
    AskFor<AdminSettings>(
        parent, async, action,
        [settings](const Values& values) {
            using R = Result<AdminSettings>;
            AdminSettings next = settings;
            next.signInUrl = UltraFeedback::FullAddress(values.at("store"));
            next.url = Portal::FeedbackUrl(next.signInUrl);
            next.email = values.at("email");
            if (next.email.empty() || values.at("password").empty())
                return R::Fail(Error{"missing", Tr("Enter the email and the password of your operator account."), 0});
            const auto session = AdminClient::SignIn(next.signInUrl, next.email, values.at("password"), values.at("code"));
            if (!session) {
                Error error = session.error;
                if (error.code == "two_factor_required") error.message = Tr("This account has two-factor sign-in: enter the code from your authenticator.");
                if (error.code == "two_factor_missing")
                    error.message = Tr("Every operator needs two-factor sign-in, and the time without it is over. Set it up on your account's page in a browser, then sign in here.");
                return R::Fail(error);
            }
            next.token = session.Value().token;
            return R::Succeed(next);
        },
        std::move(onSignedIn));
}

} // namespace UltraAdmin
