// UltraCloud/core/UltraCloudOAuth.cpp
// Version: 0.7.2 - a failure's reason in the person's language too (Result::localMessage)
// Version: 0.7.1 - a token that cannot be renewed because the service is not reached is no
//                  refused sign-in
// Version: 0.7.0 - the ULTRA OS account's own client is built in
// Version: 0.6.0 - a provider without a client of its own signs in through the
//                  sign-in service
// Version: 0.5.0 - the browser sign-in says its steps in the thread's log,
//                  and can be called off (SetThreadSignInCancel)
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include <UltraCloud/UltraCloudOAuth.h>
#include <UltraCloud/UltraCloudLog.h>
#include <UltraCloud/UltraCloudUltraOs.h>
#include "core/UltraCloudInternal.h"   // Tr, TrBoth, Failed

#include <ctime>

namespace UltraCloud {

namespace {
thread_local std::function<bool()> t_signInCancelled;
} // namespace

std::function<bool()> SetThreadSignInCancel(std::function<bool()> cancelled) {
    std::function<bool()> previous = std::move(t_signInCancelled);
    t_signInCancelled = std::move(cancelled);
    return previous;
}

bool SignInCancelled() { return t_signInCancelled && t_signInCancelled(); }

void EnsureOAuthAppsRegistered() {
    static const bool once = [] {
        UltraNet_OAuth2AddAppEnvPrefix("ULTRACLOUD_");
        UltraNet_OAuth2SetAppAlias("googledrive", "google");
        UltraNet_OAuth2SetAppAlias("onedrive", "microsoft");
        // The account's own applications are one public client of it, with no
        // secret to keep: the account knows it from its installation on.
        OAuthApp account;
        account.clientId = UltraOsProvider::kClientId;
        UltraNet_OAuth2SetBuiltInApp("ultraos", account);
        return true;
    }();
    (void)once;
}

std::string DefaultRedirectUri() { return "http://127.0.0.1:53682/callback"; }

void SetOAuthApp(const std::string& providerId, const OAuthApp& app) {
    EnsureOAuthAppsRegistered();
    UltraNet_OAuth2SetApp(providerId, app);
}

OAuthApp GetOAuthApp(const std::string& providerId) {
    EnsureOAuthAppsRegistered();
    OAuthApp app = UltraNet_OAuth2GetApp(providerId);
    if (!app.IsConfigured()) return OAuthApp{};
    if (app.redirectUri.empty()) app.redirectUri = DefaultRedirectUri();
    return app;
}

bool HasOAuthApp(const std::string& providerId) {
    return GetOAuthApp(providerId).IsConfigured();
}

bool UsesSignInService(const std::string& providerId) {
    if (HasOAuthApp(providerId)) return false;   // a client of its own wins
    return !UltraNet_OAuth2SignInServiceUrl().empty();
}

bool CanSignIn(const std::string& providerId) {
    return HasOAuthApp(providerId) || UsesSignInService(providerId);
}

OAuthProviderBase::OAuthProviderBase(HttpFn http, OAuthHooks hooks)
    : HttpProviderBase(std::move(http)), hooks_(std::move(hooks)) {
    if (!hooks_.authorize)
        hooks_.authorize = [](const UltraNetOAuth2Config& cfg,
                              const std::function<void(const std::string&)>& openUrl,
                              UltraNetOAuth2Token& out) {
            // The calling thread's cancel check, asked while the browser
            // answer is awaited.
            return UltraNet_OAuth2AuthorizeInteractive(cfg, openUrl, out, 300000,
                                                       [] { return SignInCancelled(); });
        };
    if (!hooks_.refresh)
        hooks_.refresh = [](const UltraNetOAuth2Config& cfg, const std::string& refreshToken,
                            UltraNetOAuth2Token& out) {
            return UltraNet_OAuth2Refresh(cfg, refreshToken, out);
        };
    if (!hooks_.serviceAuthorize)
        hooks_.serviceAuthorize = [](const UltraNetOAuth2ServiceConfig& cfg,
                                     const std::function<void(const std::string&)>& openUrl,
                                     UltraNetOAuth2Token& out) {
            return UltraNet_OAuth2AuthorizeViaService(cfg, openUrl, out, 300000,
                                                      [] { return SignInCancelled(); });
        };
    if (!hooks_.serviceRefresh)
        hooks_.serviceRefresh = [](const UltraNetOAuth2ServiceConfig& cfg,
                                   const std::string& refreshToken, UltraNetOAuth2Token& out) {
            return UltraNet_OAuth2ServiceRefresh(cfg, refreshToken, out);
        };
}

UltraNetOAuth2ServiceConfig OAuthProviderBase::OAuthServiceConfig() const {
    UltraNetOAuth2ServiceConfig cfg;
    cfg.serviceUrl = UltraNet_OAuth2SignInServiceUrl();
    cfg.providerId = SignInServiceProviderId();
    // The same scopes the direct flow asks for; the service checks them
    // against its allow-list for the provider.
    cfg.scopes     = OAuthConfig(OAuthApp{}).scopes;
    cfg.clientName = "UltraCloud";
    return cfg;
}

void OAuthProviderBase::ApplyToken(const UltraNetOAuth2Token& token, Credentials& credentials,
                                   int64_t now) {
    if (now <= 0) now = static_cast<int64_t>(std::time(nullptr));
    credentials.token = token.accessToken;
    if (!token.refreshToken.empty()) credentials.refreshToken = token.refreshToken;
    // Renew a minute early so a request never carries a token that dies mid-flight.
    credentials.tokenExpiresAt = token.expiresInSeconds > 0
        ? now + token.expiresInSeconds - 60 : 0;
    credentials.password.clear();
}

namespace {

// Why a sign-in or a renewal brought no token. The service's own words stay
// as they came ("invalid_grant - ..."): only what the network says has a
// translation, and it is not the one for a password that was refused.
LocalisedText WhyNoToken(const UltraNetResult& r) {
    if (r.message.empty()) return TrBoth("no token");
    switch (r.code) {
        case UltraNetResultCode::HostNotFound:
        case UltraNetResultCode::ConnectionRefused:
        case UltraNetResultCode::ConnectionReset:
        case UltraNetResultCode::ConnectionTimeout:
        case UltraNetResultCode::SendFailed:
        case UltraNetResultCode::ReceiveFailed:
        case UltraNetResultCode::TlsHandshakeFailed:
        case UltraNetResultCode::TlsCertificateInvalid:
        case UltraNetResultCode::TlsCertificateExpired:
            return UltraNet_ResultText(r);
        case UltraNetResultCode::Timeout:
            return LocalisedText(r.message, Tr("no answer came in time"));
        default:
            return r.message;
    }
}

} // namespace

Result OAuthProviderBase::SignIn(const Account& account,
                                 const std::function<void(const std::string& url)>& openUrl,
                                 Credentials& out) {
    (void)account;
    const bool viaService = UsesSignInService(Id());
    const OAuthApp app = GetOAuthApp(Id());
    if (!viaService && !app.IsConfigured())
        return Result::Error(ResultCode::Unsupported,
                             TrBoth("the sign-in service is off and no OAuth client id is "
                                    "configured for {0}",
                                    LocalisedText(DisplayName() +
                                                          " (set ULTRACLOUD_OAUTH_SERVICE_URL, or "
                                                          "ULTRACLOUD_" + Id() +
                                                          "_CLIENT_ID or call SetOAuthApp)",
                                                  DisplayName())));
    // The sign-in page's address goes to the log without its query, which
    // carries the request's one-time state and code challenge.
    auto logOpen = [&openUrl](const std::string& url) {
        LogToThread(LogKind::Step, "Opening the sign-in page in the browser: " +
                                   url.substr(0, url.find('?')));
        if (openUrl) openUrl(url);
    };
    UltraNetOAuth2Token token;
    UltraNetResult r;
    if (viaService) {
        const UltraNetOAuth2ServiceConfig cfg = OAuthServiceConfig();
        LogToThread(LogKind::Step, "Signing in to " + DisplayName() +
                                   " through the browser - waiting for the answer at the "
                                   "sign-in service " + cfg.serviceUrl);
        r = hooks_.serviceAuthorize(cfg, logOpen, token);
    } else {
        LogToThread(LogKind::Step, "Signing in to " + DisplayName() +
                                   " through the browser - waiting for the answer on " +
                                   app.redirectUri);
        r = hooks_.authorize(OAuthConfig(app), logOpen, token);
    }
    if (SignInCancelled()) {
        LogToThread(LogKind::Step, "The sign-in was cancelled");
        return Result::Error(ResultCode::Cancelled, TrBoth("sign-in cancelled"));
    }
    if (!r || !token.IsValid()) {
        const LocalisedText why = WhyNoToken(r);
        LogToThread(LogKind::Step, "The browser sign-in did not complete: " + why.english);
        return Result::Error(ResultCode::AuthFailed, TrBoth("sign-in failed: {0}", why));
    }
    LogToThread(LogKind::Step, "Signed in - " + DisplayName() + " gave an access token" +
                               (token.refreshToken.empty() ? std::string(" (no refresh token)")
                                                           : std::string()));
    ApplyToken(token, out);
    return Result::Ok();
}

namespace {

// A computer without a network, or a service that is down, has not refused the
// sign-in: the same call works later, and nobody has to sign in again.
ResultCode WhyNotRenewed(const UltraNetResult& r) {
    if (r.httpStatus == 429) return ResultCode::RateLimited;
    if (r.httpStatus >= 500) return ResultCode::Server;
    if (r.httpStatus > 0 || r.success) return ResultCode::AuthFailed;
    switch (r.code) {
        case UltraNetResultCode::HostNotFound:
        case UltraNetResultCode::ConnectionRefused:
        case UltraNetResultCode::ConnectionReset:
        case UltraNetResultCode::ConnectionTimeout:
        case UltraNetResultCode::SendFailed:
        case UltraNetResultCode::ReceiveFailed:
        case UltraNetResultCode::TlsHandshakeFailed:
        case UltraNetResultCode::Timeout:
            return ResultCode::Network;
        case UltraNetResultCode::Cancelled:
            return ResultCode::Cancelled;
        default:
            return ResultCode::AuthFailed;
    }
}

} // namespace

Result OAuthProviderBase::RefreshCredentials(const Account& account, Credentials& credentials) {
    (void)account;
    if (credentials.refreshToken.empty())
        return Result::Error(ResultCode::AuthFailed,
                             TrBoth("the sign-in has expired; sign in again"));
    UltraNetOAuth2Token token;
    UltraNetResult r;
    if (UsesSignInService(Id())) {
        r = hooks_.serviceRefresh(OAuthServiceConfig(), credentials.refreshToken, token);
    } else {
        const OAuthApp app = GetOAuthApp(Id());
        if (!app.IsConfigured())
            return Result::Error(ResultCode::Unsupported,
                                 TrBoth("the sign-in service is off and no OAuth client id is "
                                        "configured for {0}", DisplayName()));
        r = hooks_.refresh(OAuthConfig(app), credentials.refreshToken, token);
    }
    if (!r || !token.IsValid())
        return Result::Error(WhyNotRenewed(r), TrBoth("token refresh failed: {0}", WhyNoToken(r)),
                             r.httpStatus);
    ApplyToken(token, credentials);
    return Result::Ok();
}

} // namespace UltraCloud
