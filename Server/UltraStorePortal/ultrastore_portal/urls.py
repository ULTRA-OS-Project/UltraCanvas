"""Every address of the store, all under the one root - and the account's,
which are here too while the account has no host of its own, and in
urls_account.py when it has (identity/hosts.py). UltraVerify's are in
verify/urls.py, and in urls_verify.py for a host of its own.
"""

from django.conf import settings
from django.contrib import admin, messages
from django.contrib.auth.views import redirect_to_login
from django.shortcuts import redirect
from django.urls import include, path, re_path, register_converter, reverse
from django.views.static import serve

from .api import affiliates as referrals
from .api import chatcube as chatcube_api
from .api import billing as buying
from .accounts.operators import factor_missing
from .api import feedback, operators
from .api import news as news_api
from .api import parcels as parcels_api
from .api import promote as ads
from .api import purchases as purchases_api
from .api import recovery as recovery_keys
from .api import storage as storage_api
from .api import desk, storage_admin, support
from .api import views as api
from .identity import sso
from .identity import views as oidc
from .identity.hosts import account_page, on_account_host
from .verify.urls import operator_verify_patterns, verify_api_patterns, verify_patterns
from .web import help as help_page
from .web import account, affiliates, console, direct_ads, news, operator, operator_staff, pay, promote, reviews, shops, shops_console, storage, storage_accounts, storefront, verification


class AppId:
    regex = r"[a-z0-9][a-z0-9_-]*(?:\.[a-z0-9][a-z0-9_-]*)+"

    def to_python(self, value: str) -> str:
        return value

    def to_url(self, value: str) -> str:
        return value


register_converter(AppId, "appid")

store_patterns = ([
    path("", storefront.home, name="home"),
    path("apps/", storefront.browse, name="browse"),
    path("category/<slug:category>/", storefront.browse, name="category"),
    path("games/", storefront.games, name="games"),
    path("games/<slug:genre>/", storefront.games, name="genre"),
    path("orders/<str:public_id>/review/", shops.order_review, name="order_review"),
    path("orders/<str:public_id>/file/", shops.order_file, name="order_file"),
    path("orders/<str:public_id>/file/<int:pk>/", shops.order_file, name="order_track"),
    path("orders/<str:public_id>/return/", shops.order_return, name="order_return"),
    path("apps/<appid:app_id>/", storefront.app_detail, name="app"),
    path("apps/<appid:app_id>/download/<int:pk>/", storefront.download, name="download"),
    path("apps/<appid:app_id>/report/", storefront.report, name="report"),
    path("apps/<appid:app_id>/buy/", pay.buy, name="buy"),
    path("apps/<appid:app_id>/reviews/", reviews.all_reviews, name="app_reviews"),
    path("apps/<appid:app_id>/reviews/<int:pk>/helpful/", reviews.helpful, name="review_helpful"),
    path("apps/<appid:app_id>/reviews/<int:pk>/report/", reviews.report, name="review_report"),
    path("apps/<appid:app_id>/review/", reviews.write, name="review_write"),
    path("reports/<str:public_id>/", storefront.report_outcome, name="report_outcome"),
    path("publisher/<slug:slug>/", storefront.publisher_page, name="publisher"),
    path("help/", help_page.page, name="help"),
    path("help/write/<str:token>/", help_page.write, name="help_write"),
    path("help/<str:public_id>/", help_page.conversation, name="help_conversation"),
    path("terms/", storefront.terms, name="terms"),
    path("robots.txt", storefront.robots, name="robots"),
    path("sitemap.xml", storefront.sitemap, name="sitemap"),
], "store")

account_patterns = ([
    path("signup/", account_page(account.signup), name="signup"),
    path("verify/<str:token>/", account_page(account.verify), name="verify"),
    path("resend/", account_page(account.resend), name="resend"),
    path("shield/", account_page(account.shield_ask), name="shield"),
    path("signin/", account_page(account.SignIn.as_view(), on_store=sso.start), name="signin"),
    path("signin/code/", account_page(account.signin_code), name="signin_code"),
    path("choose/", account_page(account.choose), name="choose"),
    path("two-factor/", account_page(account.two_factor_page), name="two_factor"),
    path("factor-removal/<str:token>/", account_page(account.factor_not_me), name="factor_removal"),
    path("signout/", account_page(account.SignOut.as_view(), on_store=sso.signout), name="signout"),
    path("password/reset/", account_page(account.PasswordReset.as_view()), name="password_reset"),
    path("password/reset/sent/", account_page(account.auth_views.PasswordResetDoneView.as_view(template_name="account/reset_sent.html")), name="password_reset_done"),
    path("password/reset/<uidb64>/<token>/", account_page(account.PasswordResetConfirm.as_view()), name="password_reset_confirm"),
    path("password/", account_page(account.PasswordChange.as_view()), name="password_change"),
    path("services/<slug:client_id>/forget/", account_page(account.forget_service), name="forget_service"),
    path("recovery-keys/<str:key_id>/remove/", account_page(account.remove_recovery_key), name="remove_recovery_key"),
    path("leave/", account_page(account.leave), name="leave"),
    path("leave/keep/", account_page(account.keep), name="keep"),
    path("reactivate/", account_page(account.reactivate), name="reactivate"),
    path("", account_page(account.profile), name="profile"),
], "account")

# OpenID Connect: where another service signs a person in through the
# account (identity/views.py). They exist at the issuer, which is the
# account's host when it has one.
oidc_patterns = ([
    path(".well-known/openid-configuration", oidc.discovery, name="discovery"),
    path("oauth/jwks", oidc.jwks, name="jwks"),
    path("oauth/authorize", oidc.authorize, name="authorize"),
    path("oauth/authorize/decide", oidc.decide, name="decide"),
    path("oauth/token", oidc.token, name="token"),
    path("oauth/userinfo", oidc.userinfo, name="userinfo"),
    path("oauth/introspect", oidc.introspect, name="introspect"),
    path("oauth/revoke", oidc.revoke, name="revoke"),
    path("oauth/logout", oidc.logout, name="logout"),
    path("oauth/logout/confirm", oidc.logout_confirm, name="logout_confirm"),
], "oidc")

# The account's own JSON service (api/recovery.py): the recovery keys
# applications leave with the account. Like the OpenID Connect endpoints it
# exists at the issuer, under <account root>/v1/.
account_api_patterns = ([
    path("me/recovery-keys", recovery_keys.mine, name="recovery_keys"),
    path("me/recovery-keys/<str:key_id>", recovery_keys.mine_one, name="recovery_key"),
    path("recovery-keys/<str:key_id>", recovery_keys.info, name="recovery_key_info"),
    path("recovery-keys/<str:key_id>/code", recovery_keys.code, name="recovery_key_code"),
    path("recovery-keys/<str:key_id>/release", recovery_keys.release, name="recovery_key_release"),
], "account_api")

pay_patterns = ([
    path("pay/<str:public_id>/", pay.handoff, name="handoff"),
    path("pay/<str:public_id>/test/", pay.test_pay, name="test"),
    path("pay/<str:public_id>/return/", pay.returned, name="return"),
    path("pay/<str:public_id>/cancel/", pay.cancelled, name="cancel"),
    path("orders/<str:public_id>/", pay.order_page, name="order"),
    path("orders/<str:public_id>/licence.ulic", pay.order_licence, name="licence"),
    path("orders/<str:public_id>/download/<int:pk>/", pay.order_download, name="download"),
    path("orders/<str:public_id>/unsubscribe/", pay.order_unsubscribe, name="unsubscribe"),
], "pay")

# Cloud storage (storage/): what an account may keep online, and buying more.
storage_patterns = ([
    path("", storage.home, name="home"),
    path("<int:gigabytes>/<slug:pricing>/", storage.buy, name="buy"),
], "storage")

shops_patterns = ([
    path("basket/", shops.basket, name="basket"),
    path("basket/add/", shops.basket_add, name="basket_add"),
    path("basket/line/<int:pk>/", shops.basket_line, name="basket_line"),
    path("basket/checkout/", shops.checkout, name="checkout"),
    path("basket/done/<str:public_id>/", shops.checkout_page, name="checkout_done"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/$", shops.home, name="home"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/browse/$", shops.browse, name="browse"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/g/(?P<genre>[a-z0-9-]+)/$", shops.browse, name="genre"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/p/(?P<app_id>[a-z0-9][a-z0-9_-]*(?:\.[a-z0-9][a-z0-9_-]*)+)/$", shops.product, name="product"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/p/(?P<app_id>[a-z0-9][a-z0-9_-]*(?:\.[a-z0-9][a-z0-9_-]*)+)/sample/$", shops.sample, name="sample"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/p/(?P<app_id>[a-z0-9][a-z0-9_-]*(?:\.[a-z0-9][a-z0-9_-]*)+)/play/$", shops.play, name="play"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/p/(?P<app_id>[a-z0-9][a-z0-9_-]*(?:\.[a-z0-9][a-z0-9_-]*)+)/play/(?P<pk>\d+)/$", shops.play, name="play_track"),
    re_path(r"^(?P<shop>market|trade|video|music|books)/s/(?P<slug>[a-z0-9-]+)/$", shops.seller, name="seller"),
], "shops")

console_patterns = ([
    path("", console.home, name="home"),
    path("sales/", console.sales, name="sales"),
    path("payouts/<int:pk>/", console.payout, name="payout"),
    path("affiliates/", affiliates.console_affiliates, name="affiliates"),
    path("apply/", console.apply, name="apply"),
    path("publisher/", console.publisher_profile, name="publisher"),
    path("terms/accept/", console.accept_terms, name="accept_terms"),
    path("apps/new/", console.app_new, name="app_new"),
    path("verification/", verification.page, name="verification"),
    path("products/", shops_console.products, name="products"),
    path("products/new/", shops_console.product_new, name="product_new"),
    path("products/<appid:app_id>/", shops_console.product_edit, name="product"),
    path("products/<appid:app_id>/pictures/", shops_console.picture_add, name="product_picture_add"),
    path("products/<appid:app_id>/pictures/<int:pk>/delete/", shops_console.picture_delete, name="product_picture_delete"),
    path("products/<appid:app_id>/tracks/", shops_console.track_add, name="product_track_add"),
    path("products/<appid:app_id>/tracks/<int:pk>/delete/", shops_console.track_delete, name="product_track_delete"),
    path("products/<appid:app_id>/<slug:action>/", shops_console.product_action, name="product_action"),
    path("deliveries/", shops_console.deliveries, name="deliveries"),
    path("deliveries/<int:pk>/<slug:action>/", shops_console.delivery_action, name="delivery_action"),
    path("quotes/", shops_console.quotes, name="quotes"),
    path("quotes/<int:pk>/", shops_console.quote_answer, name="quote_answer"),
    path("reviews/", shops_console.reviews, name="reviews"),
    path("reviews/<int:pk>/reply/", shops_console.review_reply, name="review_reply"),
    path("reviews/apps/<int:pk>/reply/", reviews.answer, name="app_review_reply"),
    path("apps/<appid:app_id>/", console.app_overview, name="app"),
    path("apps/<appid:app_id>/listing/", console.app_listing, name="listing"),
    path("apps/<appid:app_id>/icon/", console.icon_upload, name="icon_upload"),
    path("apps/<appid:app_id>/screenshots/", console.screenshot_add, name="screenshot_add"),
    path("apps/<appid:app_id>/screenshots/<int:pk>/delete/", console.screenshot_delete, name="screenshot_delete"),
    path("apps/<appid:app_id>/promote/", promote.promote_app, name="promote"),
    path("apps/<appid:app_id>/releases/new/", console.release_new, name="release_new"),
    path("apps/<appid:app_id>/releases/<int:pk>/", console.release_detail, name="release"),
    path("apps/<appid:app_id>/releases/<int:pk>/packages/", console.package_add, name="package_add"),
    path("apps/<appid:app_id>/releases/<int:pk>/packages/<int:package_pk>/edit/", console.package_edit, name="package_edit"),
    path("apps/<appid:app_id>/releases/<int:pk>/packages/<int:package_pk>/delete/", console.package_delete, name="package_delete"),
    path("apps/<appid:app_id>/releases/<int:pk>/<slug:action>/", console.release_action, name="release_action"),
], "console")

operator_patterns = ([
    path("", operator.home, name="home"),
    path("publishers/", operator.publishers, name="publishers"),
    path("publishers/<slug:slug>/", operator.publisher, name="publisher"),
    path("releases/<int:pk>/", operator.release, name="release"),
    path("packages/<int:pk>/", operator.package, name="package"),
    path("apps/", operator.apps, name="apps"),
    path("apps/<appid:app_id>/<slug:action>/", operator.app_action, name="app_action"),
    path("products/<appid:app_id>/", operator.product, name="product"),
    path("reports/<int:pk>/", operator.report, name="report"),
    path("reviews/<int:pk>/", reviews.operator_review, name="review"),
    path("orders/", operator.orders, name="orders"),
    path("orders/<int:pk>/", operator.order, name="order"),
    path("tax/", operator.tax_page, name="tax"),
    path("payouts/", operator.payouts_page, name="payouts"),
    path("payouts/<int:pk>/", operator.payout_page, name="payout"),
    path("affiliates/", affiliates.operator_affiliates, name="affiliates"),
    path("affiliates/<int:pk>/", affiliates.operator_affiliate, name="affiliate"),
    path("affiliates/payouts/", affiliates.operator_payouts, name="affiliate_payouts"),
    path("affiliates/payouts/<int:pk>/", affiliates.operator_payout, name="affiliate_payout"),
    path("publish/", operator.publish, name="publish"),
    path("promote/", promote.operator_home, name="promote"),
    path("promote/policy/", promote.operator_policy, name="policy"),
    path("promote/ads/", direct_ads.operator_ads, name="ads"),
    path("promote/ads/<int:pk>/", direct_ads.operator_ads, name="ad"),
    path("storage/", storage.operator_storage, name="storage"),
    path("storage/accounts/", storage_accounts.operator_accounts, name="storage_accounts"),
    path("storage/accounts/<int:pk>/", storage_accounts.operator_account, name="storage_account"),
    path("storage/shared/", storage.operator_shared, name="storage_shared"),
    path("audit/", operator.audit, name="audit"),
    path("staff/", operator_staff.operators, name="staff"),
    path("staff/<int:pk>/", operator_staff.operator, name="staff_member"),
    path("me/", operator_staff.me, name="me"),
    path("join/<str:token>/", operator_staff.join, name="join"),
    path("news/", news.operator_news, name="news"),
    path("news/new/", news.operator_news_edit, name="news_new"),
    path("news/<int:pk>/", news.operator_news_edit, name="news_edit"),
    path("news/<int:pk>/picture/<slug:action>/", news.operator_news_picture, name="news_picture"),
    path("news/<int:pk>/<slug:action>/", news.operator_news_action, name="news_action"),
    *operator_verify_patterns,
], "operator")

api_patterns = ([
    path("catalog.json", api.catalog_json, name="catalog"),
    path("catalog.json.sig", api.catalog_signature, name="catalog_signature"),
    path("apps", api.apps, name="apps"),
    path("apps/<appid:app_id>", api.app, name="app"),
    path("categories", api.categories, name="categories"),
    path("products", api.products, name="products"),
    path("products/<appid:app_id>", api.product, name="product"),
    path("publishers/<slug:slug>", api.publisher, name="publisher"),
    path("publish/key", api.publish_key, name="publish_key"),
    path("terms/current", api.terms_current, name="terms_current"),
    path("reports", api.reports, name="reports"),
    path("reports/<str:public_id>/outcome", api.report_outcome, name="report_outcome"),
    path("checkout", buying.checkout, name="checkout"),
    path("orders/<str:public_id>", buying.order, name="order"),
    path("orders/<str:public_id>/receipt", buying.receipt, name="receipt"),
    path("orders/<str:public_id>/download", buying.download, name="download"),
    path("orders/<str:public_id>/subscription/cancel", buying.subscription_cancel, name="subscription_cancel"),
    path("licences/<str:licence_id>", buying.licence, name="licence"),
    path("keys", buying.keys, name="keys"),
    path("stripe/webhook", buying.stripe_webhook, name="stripe_webhook"),
    path("skrill/status", buying.skrill_status, name="skrill_status"),
    path("skrill/recurring", buying.skrill_recurring, name="skrill_recurring"),
    # The pass a ChatCube relay takes for a paid plan (api/chatcube.py).
    path("chatcube/plan-pass", chatcube_api.plan_pass, name="chatcube_plan_pass"),
    path("storage", storage_api.mine, name="storage"),
    path("storage/plans", storage_api.plans, name="storage_plans"),
    path("storage/list", storage_api.listing, name="storage_list"),
    path("storage/folder", storage_api.folder, name="storage_folder"),
    path("storage/upload", storage_api.upload, name="storage_upload"),
    path("storage/finish", storage_api.finish, name="storage_finish"),
    path("storage/cancel", storage_api.cancel, name="storage_cancel"),
    path("storage/download", storage_api.download, name="storage_download"),
    path("storage/move", storage_api.move, name="storage_move"),
    path("storage/delete", storage_api.delete, name="storage_delete"),
    path("storage/share", storage_api.share, name="storage_share"),
    path("storage/unshare", storage_api.unshare, name="storage_unshare"),
    path("storage/shared", storage_api.shared, name="storage_shared"),
    # The team's application UltraCloud Admin (api/storage_admin.py).
    path("storage/admin/economics", storage_admin.route(GET=storage_admin.figures), name="storage_economics"),
    path("storage/admin/hosters", storage_admin.route(GET=storage_admin.hosters, POST=storage_admin.hoster_add), name="storage_hosters"),
    path("storage/admin/hosters/<int:pk>", storage_admin.route(PUT=storage_admin.hoster_put, DELETE=storage_admin.hoster_delete), name="storage_hoster"),
    path("storage/admin/hosters/<int:pk>/prices", storage_admin.route(POST=storage_admin.price_put), name="storage_hoster_prices"),
    path("storage/admin/hosters/<int:pk>/prices/<int:price>", storage_admin.route(DELETE=storage_admin.price_delete), name="storage_hoster_price"),
    path("storage/admin/payments", storage_admin.route(PUT=storage_admin.payments), name="storage_payments"),
    path("storage/admin/plans", storage_admin.route(GET=storage_admin.plans, POST=storage_admin.plan_add), name="storage_admin_plans"),
    path("storage/admin/plans/<int:pk>", storage_admin.route(PUT=storage_admin.plan_put, DELETE=storage_admin.plan_delete), name="storage_admin_plan"),
    path("storage/admin/settings", storage_admin.route(PUT=storage_admin.settings_put), name="storage_admin_settings"),
    path("affiliates/click", referrals.click, name="affiliate_click"),
    path("affiliates/programme", referrals.programme_route(GET=referrals.programme), name="affiliate_programme"),
    path("affiliates/me", referrals.programme_route(GET=referrals.me, POST=referrals.apply, PUT=referrals.edit), name="affiliate_me"),
    path("affiliates/me/phone", referrals.programme_route(POST=referrals.send_code), name="affiliate_phone"),
    path("affiliates/me/phone/confirm", referrals.programme_route(POST=referrals.confirm_code), name="affiliate_phone_confirm"),
    path("affiliates/me/pause", referrals.programme_route(POST=referrals.pause), name="affiliate_pause"),
    path("affiliates/me/resume", referrals.programme_route(POST=referrals.resume), name="affiliate_resume"),
    path("affiliates/me/sanctions/<int:pk>/statement", referrals.programme_route(POST=referrals.statement), name="affiliate_statement"),
    path("affiliates/me/numbers", referrals.programme_route(GET=referrals.numbers), name="affiliate_numbers"),
    path("affiliates/me/commissions", referrals.programme_route(GET=referrals.commissions), name="affiliate_commissions"),
    path("affiliates/me/products", referrals.programme_route(GET=referrals.products), name="affiliate_products"),
    path("affiliates/me/payouts", referrals.programme_route(GET=referrals.payouts), name="affiliate_payouts"),
    path("affiliates/me/payouts/<int:pk>", referrals.programme_route(GET=referrals.payout), name="affiliate_payout"),
    path("affiliates/me/payouts/<int:pk>/csv", referrals.programme_route(GET=referrals.payout_csv), name="affiliate_payout_csv"),
    path("parcels", parcels_api.parcels, name="parcels"),
    path("parcels/seen", parcels_api.parcels_seen, name="parcels_seen"),
    path("purchases", purchases_api.purchases, name="purchases"),
    path("promote/decide", ads.decide, name="promote_decide"),
    path("promote/events", ads.events, name="promote_events"),
    path("promote/why/<str:token>", ads.why, name="promote_why"),
    path("promote/library", ads.library, name="promote_library"),
    path("promote/skrill/status", buying.skrill_status, name="promote_skrill_status"),   # the address of 0.22.0 and before
], "api")

# The feedback board (api/feedback.py), under <root>/feedback/ - where the
# UltraFeedback applications look for it. Its addresses end without a slash,
# as the rest of the JSON service's do.
feedback_patterns = ([
    path("healthz", feedback.route(GET=feedback.healthz), name="healthz"),
    path("v1/products", feedback.route(GET=feedback.products), name="products"),
    path("v1/kinds", feedback.route(GET=feedback.kinds), name="kinds"),
    path("v1/roadmap", feedback.route(GET=feedback.roadmap), name="roadmap"),
    path("v1/items", feedback.route(GET=feedback.list_items, POST=feedback.add_item), name="items"),
    path("v1/help/answers", feedback.route(POST=feedback.help_answers), name="help_answers"),
    path("v1/items/similar", feedback.route(GET=feedback.similar), name="similar"),
    path("v1/items/<int:item_id>", feedback.route(GET=feedback.get_item), name="item"),
    path("v1/items/<int:item_id>/comments", feedback.route(POST=feedback.add_comment), name="comments"),
    path("v1/items/<int:item_id>/vote", feedback.route(PUT=feedback.vote_on, DELETE=feedback.vote_off), name="vote"),
    path("v1/items/<int:item_id>/follow", feedback.route(PUT=feedback.follow_on, DELETE=feedback.follow_off), name="follow"),
    path("v1/items/<int:item_id>/seen", feedback.route(POST=feedback.seen), name="seen"),
    path("v1/items/<int:item_id>/attachments", feedback.route(POST=feedback.add_attachment), name="attachments"),
    path("v1/items/<int:item_id>/attachments/<int:attachment_id>", feedback.route(GET=feedback.get_attachment), name="attachment"),
    path("v1/me", feedback.route(GET=feedback.me), name="me"),
    path("v1/me/settings", feedback.route(PUT=feedback.my_settings), name="my_settings"),
    path("v1/me/items", feedback.route(GET=feedback.my_items), name="my_items"),
    path("v1/me/following", feedback.route(GET=feedback.my_following), name="my_following"),
    path("v1/admin/me", feedback.route(GET=feedback.admin_me), name="admin_me"),
    path("v1/admin/items", feedback.route(GET=feedback.admin_items), name="admin_items"),
    path("v1/admin/items/<int:item_id>", feedback.route(GET=feedback.admin_item, PUT=feedback.admin_update), name="admin_item"),
    path("v1/admin/items/<int:item_id>/comments", feedback.route(POST=feedback.admin_comment), name="admin_comments"),
    path("v1/admin/items/<int:item_id>/open", feedback.route(POST=feedback.admin_open), name="admin_open"),
    path("v1/admin/conversations", feedback.route(POST=feedback.admin_begin), name="admin_begin"),
    path("v1/admin/items/<int:item_id>/forward", feedback.route(POST=feedback.admin_forward), name="admin_forward"),
    path("v1/admin/items/<int:item_id>/merge", feedback.route(POST=feedback.admin_merge), name="admin_merge"),
    path("v1/admin/replies", feedback.route(GET=feedback.admin_replies), name="admin_replies"),
    path("v1/admin/replies/<str:reply_id>", feedback.route(PUT=feedback.admin_put_reply, DELETE=feedback.admin_delete_reply), name="admin_reply"),
    path("v1/admin/products", feedback.route(GET=feedback.admin_products), name="admin_products"),
    path("v1/admin/products/<str:product_id>", feedback.route(PUT=feedback.admin_put_product), name="admin_product"),
    path("v1/admin/stats", feedback.route(GET=feedback.admin_stats), name="admin_stats"),
], "feedback")

# Advertising (UltraAds): a publisher's campaigns and balance, and what
# everyone reaches from an advertisement. The addresses say "promote", not
# "ads": content blockers refuse the latter by pattern, and a publisher who
# runs one must still reach the console.
promote_patterns = ([
    path("", promote.home, name="home"),
    path("places/", direct_ads.places, name="places"),
    path("advertise/", direct_ads.advertise, name="advertise"),
    path("campaigns/<int:pk>/", promote.campaign, name="campaign"),
    path("campaigns/<int:pk>/ad/", direct_ads.change, name="direct_edit"),
    path("campaigns/<int:pk>/edit/", promote.campaign_edit, name="campaign_edit"),
    path("campaigns/<int:pk>/words/", promote.campaign_words, name="campaign_words"),
    path("campaigns/<int:pk>/bids/", promote.campaign_bids, name="campaign_bids"),
    path("campaigns/<int:pk>/report.csv", promote.campaign_csv, name="campaign_csv"),
    path("campaigns/<int:pk>/<slug:state>/", promote.campaign_state, name="campaign_state"),
    path("balance/", promote.balance, name="balance"),
    path("topup/<str:public_id>/", promote.topup, name="topup"),
    path("topup/<str:public_id>/test/", promote.topup_test, name="topup_test"),
    path("topup/<str:public_id>/return/", promote.topup_return, name="topup_return"),
    path("topup/<str:public_id>/cancel/", promote.topup_cancel, name="topup_cancel"),
    path("go/<str:token>/", promote.go, name="go"),
    path("why/<str:token>/", promote.why, name="why"),
    path("report/<str:token>/", promote.report_ad, name="report"),
    path("library/", promote.library, name="library"),
    path("policy/", promote.policy, name="policy"),
], "promote")

# UltraAffiliates (web/affiliates.py): the affiliate's own pages, and the
# links - /r/<handle>/ to the shop, /r/<handle>/<app>/ to a product - each
# with its QR code as a picture beside it (qr.svg, qr.png).
affiliate_patterns = ([
    path("", affiliates.home, name="home"),
    path("links/", affiliates.links, name="links"),
    path("products/", affiliates.products, name="products"),
    path("phone/", affiliates.phone, name="phone"),
    path("edit/", affiliates.edit, name="edit"),
    path("pause/", affiliates.pause, name="pause"),
    path("statement/<int:pk>/", affiliates.statement, name="statement"),
    path("payouts/<int:pk>/", affiliates.payout, name="payout"),
    path("payouts/<int:pk>/csv/", affiliates.payout_csv, name="payout_csv"),
    path("payouts/<int:pk>/document/", affiliates.payout_document, name="payout_document"),
    path("join/<str:handle>/", affiliates.join, name="join"),
    re_path(r"^join/(?P<handle>[^/]+)/qr\.(?P<kind>svg|png)$", affiliates.join_qr, name="join_qr"),
], "affiliate")

# ULTRA OS News (news/): the public pages, the Atom feed, and the JSON
# service the desktop's ULTRA OS News widget reads.
news_patterns = ([
    path("", news.news_list, name="list"),
    path("feed.atom", news_api.atom, name="atom"),
    path("v1/posts", news_api.posts, name="posts"),
    path("v1/categories", news_api.categories, name="categories"),
    path("v1/admin/me", news_api.route(GET=news_api.admin_me), name="admin_me"),
    path("v1/admin/posts", news_api.route(GET=news_api.admin_posts, POST=news_api.admin_add), name="admin_posts"),
    path("v1/admin/posts/<int:post_id>", news_api.route(GET=news_api.admin_get, PUT=news_api.admin_put, DELETE=news_api.admin_delete), name="admin_post"),
    path("v1/admin/posts/<int:post_id>/publish", news_api.route(POST=news_api.admin_publish), name="admin_publish"),
    path("v1/admin/posts/<int:post_id>/unpublish", news_api.route(POST=news_api.admin_unpublish), name="admin_unpublish"),
    path("v1/admin/posts/<int:post_id>/pictures", news_api.route(POST=news_api.admin_picture_add), name="admin_pictures"),
    path("v1/admin/pictures/<int:picture_id>", news_api.route(PUT=news_api.admin_picture_put, DELETE=news_api.admin_picture_delete),
         name="admin_picture"),
    path("<slug:slug>/", news.news_post, name="post"),
], "news")

# The team's applications signing an operator in (api/operators.py).
# Helping people: what UltraAdminSupport asks (api/support.py). tests/test_staff.py walks over every one.
support_patterns = ([
    path("search", support.route(POST=support.search), name="search"),
    path("people/open", support.route(POST=support.person_open), name="person_open"),
    path("people/<int:pk>/sign-out", support.route(POST=support.person_sign_out), name="person_sign_out"),
    path("people/<int:pk>/storage", support.route(POST=support.person_storage), name="person_storage"),
    path("people/<int:pk>/factor", support.route(POST=support.person_factor), name="person_factor"),
    path("factors", support.route(GET=support.factors), name="factors"),
    path("factors/<int:pk>/confirm", support.route(POST=support.factor_confirm), name="factor_confirm"),
    path("factors/<int:pk>/stop", support.route(POST=support.factor_stop), name="factor_stop"),
    path("orders", support.route(GET=support.orders), name="orders"),
    path("orders/<str:public_id>", support.route(GET=support.order), name="order"),
    path("orders/<str:public_id>/refund", support.route(POST=support.order_refund), name="order_refund"),
    path("orders/<str:public_id>/end-recurring", support.route(POST=support.order_end_recurring), name="order_end_recurring"),
    path("refunds", support.route(GET=support.refund_requests), name="refunds"),
    path("refunds/<int:pk>/decide", support.route(POST=support.refund_decide), name="refund_decide"),
    path("refunds/<int:pk>/withdraw", support.route(POST=support.refund_withdraw), name="refund_withdraw"),
    path("reports", support.route(GET=support.reports), name="reports"),
    path("reports/<int:pk>", support.route(GET=support.report), name="report"),
    path("reports/<int:pk>/decide", support.route(POST=support.report_decide), name="report_decide"),
    path("apps/<appid:app_id>/<slug:action>", support.route(POST=support.app_action), name="app_action"),
    path("reviews/<int:pk>/<slug:action>", support.route(POST=support.review_action), name="review_action"),
    path("shared/<slug:action>", support.route(POST=support.shared_action), name="shared_action"),
], "support")

# What the team decides beside that (api/desk.py): the kinds are desk/'s, and tests/test_desk.py walks over every one.
desk_patterns = ([
    path("kinds", desk.route(GET=desk.kinds), name="kinds"),
    path("<str:kind>", desk.route(GET=desk.listing, POST=desk.do_listed), name="list"),
    path("<str:kind>/<str:pk>", desk.route(GET=desk.sheet, POST=desk.do), name="sheet"),
    path("<str:kind>/<str:pk>/files/<str:name>", desk.route(GET=desk.file, POST=desk.file), name="file"),
], "desk")

operators_patterns = ([
    path("signin", operators.route(POST=operators.signin), name="signin"),
    path("signout", operators.route(POST=operators.signout), name="signout"),
    path("me", operators.route(GET=operators.me), name="me"),
    path("waiting", operators.route(GET=operators.waiting), name="waiting"),
], "operators")


def admin_signin(request):
    target = request.GET.get("next") or reverse("admin:index")
    if not request.user.is_authenticated:
        return redirect_to_login(target)
    if request.user.is_staff:
        # An operator whose second factor is missing sets it up first: that page says so.
        return redirect("operator:home" if factor_missing(request.user) else "admin:index")
    # Signed in, and not an operator: another of their accounts may be one.
    # They pick it, or add it, on the chooser; nothing goes on by itself, so
    # a wrong pick comes back here once and does not go round.
    if not on_account_host(request):
        return sso.start(request, target=target, choose=True)
    messages.warning(request, f"{request.user.email} is not an operator's account. Choose one that is.")
    return redirect_to_login(target, reverse("account:choose"))


urlpatterns = [
    # Before the links themselves: "qr.svg" has the shape of an app's id.
    re_path(r"^r/(?P<handle>[^/]+)/qr\.(?P<kind>svg|png)$", affiliates.link_qr, name="affiliate_link_qr"),
    re_path(r"^r/(?P<handle>[^/]+)/(?P<app_id>[a-z0-9][a-z0-9_-]*(?:\.[a-z0-9][a-z0-9_-]*)+)/qr\.(?P<kind>svg|png)$", affiliates.link_qr, name="affiliate_product_link_qr"),
    path("r/<str:handle>/", affiliates.go, name="affiliate_link"),
    path("r/<str:handle>/<appid:app_id>/", affiliates.go, name="affiliate_product_link"),
    path("affiliate/", include(affiliate_patterns)),
    path("", include(store_patterns)),
    path("", include(shops_patterns)),
    path("storage/", include(storage_patterns)),
    path("", include(pay_patterns)),
    path("account/", include(account_patterns)),
    path("", include(oidc_patterns)),
    path("sso/callback", sso.callback, name="sso_callback"),
    path("console/", include(console_patterns)),
    path("promote/", include(promote_patterns)),
    path("operator/", include(operator_patterns)),
    path("verify/", include(verify_patterns)),
    path("v1/", include(account_api_patterns)),
    path("v1/", include(verify_api_patterns)),
    path("v1/", include(api_patterns)),
    path("v1/operators/", include(operators_patterns)),
    path("v1/support/", include(support_patterns)),
    path("v1/desk/", include(desk_patterns)),
    path("feedback/", include(feedback_patterns)),
    path("news/", include(news_patterns)),
    path("healthz", api.healthz, name="healthz"),
    # The admin site has no sign-in of its own: the account's, with its
    # second factor and its record of the sign-in.
    path("admin/login/", admin_signin),
    path("admin/", admin.site.urls),
]

if settings.DEBUG:
    # A developer's machine has no web server in front: the pictures and the
    # published packages from the folders nginx serves in production
    # (deploy/nginx.conf), restricted/ behind the same signed link.
    urlpatterns += [
        path("media/<path:path>", serve, {"document_root": settings.MEDIA_ROOT}),
        path("v1/packages/<path:path>", serve, {"document_root": settings.PUBLISH_DIR / "v1" / "packages"}),
        path("v1/restricted/<path:path>", pay.restricted_file),
    ]
