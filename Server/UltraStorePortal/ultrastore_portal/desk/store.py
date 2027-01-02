"""The store on the desk: the publishers that applied and those there are,
the releases and the shops' new products in review, and the apps with the
editor's picks. What the operator's pages of the same names do
(web/operator.py), through the same functions."""

from __future__ import annotations

from django.conf import settings
from django.db.models import Q
from django.http import FileResponse

from ..shops import services as shops
from ..shops.models import Product
from ..store import catalog, constants, services, verification
from ..store.models import App, AuditEntry, Package, Publisher, Release
from ..store.packages import package_path
from . import sheets
from .sheets import LINES, TICK, Act, Asked, Field, Kind, Label, Listing, Row, Sheet, badge, facts, history, kind, link, money, notes, opens, pictures, several, table, words

TONES = {"applied": "wait", "submitted": "wait", "approved": "good", "published": "good", "rejected": "bad", "suspended": "bad", "changes": "info"}
MESSAGE = Field("message", Label("Message to the publisher"), LINES)
NEEDED = Field("message", Label("Message to the publisher"), LINES, required=True)
MAILED = Label("The message is mailed to the publisher.")


def address(path: str) -> str:
    return path if path.startswith(("https://", "http://")) else settings.BASE_URL + path


def state_of(name: str, state: str) -> dict:
    return badge(name, TONES.get(state, ""))


def price(app: App) -> dict | Label:
    if app.is_free:
        return Label("Free")
    amount = money(app.price, app.currency)
    return several(amount, Label("per month" if app.pricing_model == "monthly" else "per year")) if app.pricing_model in ("monthly", "yearly") else amount


def age(app: App) -> str | Label:
    return app.get_age_rating_display() if app.age_rating else Label("Everyone")


def past(target_kind: str, target: str) -> dict:
    return history(AuditEntry.objects.filter(target_kind=target_kind, target=target)[:30])


def size(count: int) -> str:
    return f"{count / 1_000_000:.1f} MB" if count >= 100_000 else f"{count / 1000:.1f} kB"


def _standing(app: App) -> Label:
    return Label("Suspended") if app.suspended else Label("Published") if app.is_public else Label("Not public")


# ---------------------------------------------------------- the publishers

@kind
class PublisherKind(Kind):
    kind, area, name = "publisher", "store", Label("Publishers")
    filters = (("applied", Label("Applied")), ("approved", Label("Approved")), ("suspended", Label("Suspended")), ("rejected", Label("Rejected")), ("", Label("Everybody")))
    searches = True

    def listing(self, user, state, words_, offset, limit):
        found = Publisher.objects.all()
        if state:
            found = found.filter(state=state)
        if words_:
            found = found.filter(Q(name__icontains=words_) | Q(slug__icontains=words_) | Q(support_email__iexact=words_))
        found = found.order_by("created", "pk") if state == Publisher.APPLIED else found.order_by("-created", "-pk")
        return Listing([Row(p.slug, p.name, [p.support_email, p.created], [state_of(p.get_state_display(), p.state)]) for p in found[offset:offset + limit]], found.count())

    def find(self, pk):
        return Publisher.objects.filter(slug=pk).first()

    def sheet(self, user, p):
        people = [(m.user.display_name, m.user.email, Label(m.get_role_display()), m.user.email_verified) for m in p.members.select_related("user")]
        who = verification.shown_to_operator(p)
        rows = [(Label("Publisher id"), p.slug), (Label("Website"), link(p.website) if p.website else ""), (Label("Contact"), p.support_email), (Label("Applied"), p.created),
                (Label("Terms accepted"), p.terms_accepted_at), (Label("Version of the terms"), p.terms_version)]
        if settings.VERIFY:
            rows.append((Label("Verified as"), Label("Not verified") if who is None else f"{who['name']}, {who['register']} {who['number']}" if who.get("id") else Label("A person whose identity was checked")))
        blocks = [facts("", *rows), words(Label("About"), p.description) if p.description else None]
        if p.advertiser_only:
            blocks.append(notes("", [Label("Advertises without a shop: each of their ads is confirmed one by one.")]))
        if p.decision_message:
            blocks.append(words(Label("The last message to them"), p.decision_message))
        blocks += [
            table(Label("People"), [Label("Name"), Label("Email"), Label("Role"), Label("Address confirmed")], people),
            table(Label("Apps"), [Label("App"), Label("State")], [(opens("app", app.app_id, app.name), _standing(app)) for app in p.apps.all()[:100]], Label("No app yet.")),
            past("publisher", p.slug)]
        return Sheet(p.name, p.support_email, [state_of(p.standing, p.state)], blocks, page=settings.BASE_URL + p.get_absolute_url() if p.approved and not p.advertiser_only else "")

    def acts(self, user, p):
        if p is None:
            return []

        def decide(action: str):
            def run(asked: Asked) -> Label:
                services.decide_publisher(p, asked.user, action, asked["message"])
                return Label("Decided. The publisher reads it by mail.")
            return run
        approve = Act("approve", Label("Approve"), decide("approve"), "review.decide", (MESSAGE,), MAILED, "main")
        reject = Act("reject", Label("Reject"), decide("reject"), "review.decide", (NEEDED,), MAILED, "danger")
        suspend = Act("suspend", Label("Suspend"), decide("suspend"), "review.decide", (NEEDED,), Label("Everything of this publisher leaves the store. The message is mailed to them."), "danger")
        reinstate = Act("reinstate", Label("Reinstate"), decide("reinstate"), "review.decide", (MESSAGE,), MAILED, "main")
        return {Publisher.APPLIED: [approve, reject], Publisher.REJECTED: [approve], Publisher.APPROVED: [suspend], Publisher.SUSPENDED: [reinstate]}.get(p.state, [])


# ------------------------------------------------------------ the releases

@kind
class ReleaseKind(Kind):
    kind, area, name = "release", "store", Label("App releases")
    filters = (("submitted", Label("In review")), ("", Label("All releases")))

    def listing(self, user, state, words_, offset, limit):
        found = Release.objects.select_related("app__publisher")
        found = found.filter(state=Release.SUBMITTED).order_by("submitted_at", "pk") if state else found.order_by("-pk")
        latest = catalog.latest_snapshot()
        block = facts(Label("The catalog the applications read"), (Label("Number"), latest.sequence), (Label("Published"), latest.created)) if latest is not None else None
        return Listing([Row(str(r.pk), f"{r.app.name} {r.version}", [r.app.publisher.name, r.submitted_at or r.created], [state_of(r.get_state_display(), r.state)])
                        for r in found[offset:offset + limit]], found.count(), [block] if block else [])

    def find(self, pk):
        return Release.objects.select_related("app__publisher").filter(pk=pk).first() if pk.isdecimal() and len(pk) < 19 else None

    def sheet(self, user, r):
        app, packages = r.app, list(r.packages.all())
        against = [*([] if app.publisher.approved else [Label("The publisher is not in good standing.")]), *services.listing_problems(app), *services.release_problems(r)]
        missing = services.missing_dependencies(r)
        if missing:
            against.append(f"Missing: {', '.join(missing)}")
        addresses = [(Label(name), link(url)) for name, url in (("Website", app.homepage), ("Support", app.support_url), ("Privacy", app.privacy_url), ("Source code", app.source_url)) if url]
        blocks = [
            notes(Label("Speaks against it"), against, "bad") if against else notes(Label("The automatic checks"), [Label("Nothing is missing. The packages are readable and were hashed on upload.")], "good"),
            notes("", [Label("Nobody looked for malware and nobody started it: download the build and try it.")], "wait") if r.state == Release.SUBMITTED else None,
            table(Label("Packages"), [Label("System"), Label("Processor"), Label("System at least"), Label("Program file"), Label("Size"), Label("SHA-256")],
                  [(p.os_name, p.arch, " ".join(filter(None, [f"{p.min_os}+" if p.min_os else "", p.variant])), p.entry, size(p.size), p.sha256) for p in packages]),
            sheets.files(Label("The builds"), [{"name": self.file_name(r, p), "title": f"{p.os_name} {p.arch}", "size": size(p.size), "path": f"release/{r.pk}/files/{p.pk}", "logged": False}
                                               for p in packages]),
            pictures(Label("The store listing"), [(address(app.icon.url), app.name)] * bool(app.icon) + [(address(shot.image.url), Label("Screenshot")) for shot in app.screenshots.all()]),
            words(app.summary, app.description),
            facts("", (Label("App id"), app.app_id), (Label("Publisher"), opens("publisher", app.publisher.slug, app.publisher.name)), (Label("Kind"), Label(app.get_kind_display())),
                  (Label("Category"), app.category_name), (Label("Price"), price(app)), (Label("Days of trial"), app.trial_days or ""), (Label("Licence"), app.license),
                  (Label("Age"), age(app)), *addresses, (Label("Depends on"), r.depends_text)),
            words(Label("What's new"), r.notes) if r.notes else None,
            words(Label("The decision"), f"{r.review_message}\n{r.reviewed_by or ''}".strip()) if r.review_message else None,
            table(Label("Other releases of this app"), [Label("Version"), Label("State"), Label("Made on")],
                  [(opens("release", o.pk, o.version), Label(o.get_state_display()), o.created) for o in app.releases.exclude(pk=r.pk)[:50]], Label("This is the first.")),
            past("release", str(r))]
        return Sheet(f"{app.name} {r.version}", app.publisher.name, [state_of(r.get_state_display(), r.state)], blocks, page=settings.BASE_URL + app.get_absolute_url() if app.is_public else "")

    def acts(self, user, r):
        if r is None:
            def publish(asked: Asked) -> Label:
                made = catalog.publish_catalog(asked.user, force=asked["force"])[1]
                return Label("The catalog is published.") if made else Label("Nothing changed: the catalog stands.")
            return [Act("publish", Label("Publish the catalog"), publish, "publish", (Field("force", Label("Also when nothing changed"), TICK),),
                        Label("A decision publishes the catalog by itself. This does it now."))]
        if r.state != Release.SUBMITTED:
            return []

        def decide(action: str):
            def run(asked: Asked) -> Label:
                services.decide_release(r, asked.user, action, asked["message"])
                return Label("Decided. The publisher reads it by mail.")
            return run
        return [Act("approve", Label("Approve and publish"), decide("approve"), "review.decide", (MESSAGE,), MAILED, "main"),
                Act("changes", Label("Request changes"), decide("changes"), "review.decide", (NEEDED,), MAILED),
                Act("reject", Label("Reject"), decide("reject"), "review.decide", (NEEDED,), MAILED, "danger")]

    @staticmethod
    def file_name(r: Release, p: Package) -> str:
        return f"{r.app.app_id}-{r.version}-{p.os}-{p.arch}.{p.format}"

    def file(self, user, r, name, logged):
        found = r.packages.filter(pk=name).first() if name.isdecimal() and len(name) < 19 else None
        path = package_path(found.sha256, found.format) if found is not None else None
        if path is None or not path.is_file():
            return None
        return FileResponse(open(path, "rb"), as_attachment=True, filename=self.file_name(r, found))


# --------------------------------------------- the shops' new products

@kind
class ProductKind(Kind):
    kind, area, name = "product", "store", Label("Shop products")
    filters = (("waiting", Label("In review")), ("", Label("All products")))
    searches = True

    def listing(self, user, state, words_, offset, limit):
        found = shops.waiting() if state else Product.objects.select_related("app__publisher").order_by("-pk")
        if words_:
            found = found.filter(Q(app__name__icontains=words_) | Q(app__app_id__iexact=words_) | Q(app__publisher__name__icontains=words_))
        on = shops.review_on()
        said = Label("New products wait for a look.") if on else Label("New products are in the shops as soon as their merchant publishes them.")
        return Listing([Row(p.app.app_id, p.app.name, [p.app.publisher.name, Label(p.shop_name), p.submitted_at or p.app.created], [self.state(p)]) for p in found[offset:offset + limit]], found.count(),
                       [notes("", [said])])

    @staticmethod
    def state(p: Product) -> dict:
        if p.app.suspended:
            return badge(Label("Suspended"), "bad")
        return badge(Label("In review"), "wait") if p.waiting else badge(Label("In the shop"), "good") if p.live else badge(Label("Not in the shop"))

    def find(self, pk):
        return Product.objects.select_related("app__publisher", "reviewed_by").filter(app__app_id=pk).first()

    def sheet(self, user, p):
        app, lacks = p.app, shops.problems_of(p)
        rows = [(Label("Merchant"), opens("publisher", app.publisher.slug, app.publisher.name)), (Label("Shop"), Label(p.shop_name)), (Label("Kind"), Label(p.kind_name)), (Label("Price"), price(app)),
                (Label("From a quantity"), str(p.price_tiers) if p.price_tiers else ""), (Label("Category"), p.genre_name), (Label("Creator"), p.creator), (Label("Search words"), str(app.tags) if app.tags else ""),
                (Label("Age"), age(app)), (Label("Marked explicit"), True if p.explicit else ""), (Label("Licence"), p.licence_name if p.licence else Label("All rights reserved"))]
        if p.kind == "goods":
            rows += [(Label("Condition"), Label(p.condition_name) if p.condition_name else ""), (Label("In stock"), p.stock),
                     (Label("Delivery"), money(p.delivery_price, app.currency) if p.delivery_price else Label("Free")),
                     (Label("Free delivery from"), money(p.free_delivery_from, app.currency) if p.delivery_price and p.free_delivery_from is not None else ""),
                     (Label("Working days on the way"), p.delivery_days), (Label("Days to return it"), p.returns_days)]
        if p.kind == "offer":
            rows += [(Label("At least"), f"{p.min_order} {p.unit_name}"), (Label("Days until it leaves"), p.lead_time_days), (Label("Made in"), p.origin_country)]
        rows += [(Label("What the buyer gets"), link(address(p.file.url))) if p.file else None, (Label("The sample"), link(address(p.sample.url))) if p.sample else None]
        tracks = [(t.position, {"text": t.title, **({"link": address(t.file.url)} if t.file else {})}) for t in p.tracks.all()] if p.has_tracks else []
        others = Product.objects.filter(app__publisher=app.publisher).exclude(pk=p.pk).select_related("app")[:12]
        decided = facts(Label("The decision"), (Label("Released"), p.confirmed_at), (Label("Asked for a change"), p.review_message), (Label("Decided by"), str(p.reviewed_by or "")))
        blocks = [
            notes(Label("Missing"), lacks, "bad") if lacks else None,
            pictures(Label("What a buyer sees"), [(address(app.icon.url), app.name)] * bool(app.icon) + [(address(image.image.url), Label("Picture")) for image in p.images.all()]),
            words(app.summary, app.description), facts("", *(row for row in rows if row is not None)),
            table(Label("Tracks"), [Label("Number"), Label("Title")], tracks) if tracks else None,
            decided if decided["rows"] else None,
            table(Label("Other products of this merchant"), [Label("Product"), Label("State")], [(opens("product", o.app.app_id, o.app.name), Label(self.state(o)["label"])) for o in others], more=0) if others else None,
            past("app", app.app_id)]
        return Sheet(app.name, app.publisher.name, [self.state(p)], blocks, version=p.version, page=settings.BASE_URL + app.get_absolute_url() if p.live and not app.suspended else "")

    def acts(self, user, p):
        if p is None:
            on = shops.review_on()

            def switch(asked: Asked) -> Label:
                shops.set_review(not on, asked.user)
                return Label("Saved.")
            return [Act("review_off", Label("Let new products in without a look"), switch, "review.decide", (), Label("New products are in the shops then as soon as their merchant publishes them. Those on the list still wait."))
                    if on else Act("review_on", Label("Look at new products first"), switch, "review.decide", (), Label("New products wait for a look then before they are in the shops."))]
        if not p.waiting or p.app.suspended:
            return []

        def decide(action: str):
            def run(asked: Asked) -> Label:
                shops.decide(p, asked.user, action, asked["message"], asked.version)
                return Label("Decided. The merchant reads it by mail.")
            return run
        mailed = Label("The message is mailed to the merchant.")
        return [Act("release", Label("Release it into the shop"), decide("release"), "review.decide", (Field("message", Label("Message to the merchant"), LINES),), mailed, "main"),
                Act("change", Label("Ask for a change"), decide("change"), "review.decide", (Field("message", Label("Message to the merchant"), LINES, required=True),), mailed)]


# ---------------------------------------------------------------- the apps

@kind
class AppKind(Kind):
    kind, area, name = "app", "store", Label("Apps")
    filters = (("", Label("All apps")), ("featured", Label("Editor's picks")), ("suspended", Label("Suspended")))
    searches = True

    def listing(self, user, state, words_, offset, limit):
        found = App.objects.exclude(kind=constants.STORAGE).select_related("publisher").order_by("name", "pk")
        if state:
            found = found.filter(**{state: True})
        if words_:
            found = found.filter(Q(name__icontains=words_) | Q(app_id__iexact=words_) | Q(publisher__name__icontains=words_))
        return Listing([Row(a.app_id, a.name, [a.publisher.name, a.app_id], self.badges(a)) for a in found[offset:offset + limit]], found.count())

    @staticmethod
    def badges(a: App) -> list[dict]:
        standing = _standing(a)
        return [badge(standing, "bad" if a.suspended else "good" if a.is_public else "")] + [badge(Label("Editor's pick"), "info")] * a.featured

    def find(self, pk):
        return App.objects.exclude(kind=constants.STORAGE).select_related("publisher").filter(app_id=pk).first()

    def sheet(self, user, a):
        blocks = [
            words(Label("Why it is suspended"), a.suspend_reason) if a.suspended else None,
            facts("", (Label("App id"), a.app_id), (Label("Publisher"), opens("publisher", a.publisher.slug, a.publisher.name)), (Label("Kind"), Label(a.get_kind_display())), (Label("Category"), a.category_name),
                  (Label("Price"), price(a))),
            words(a.summary, a.description),
            table(Label("Releases"), [Label("Version"), Label("State"), Label("Made on")], [(opens("release", r.pk, r.version), Label(r.get_state_display()), r.created) for r in a.releases.all()[:50]],
                  Label("No release yet.")),
            past("app", a.app_id)]
        return Sheet(a.name, a.publisher.name, self.badges(a), blocks, page=settings.BASE_URL + a.get_absolute_url() if a.is_public else "")

    def acts(self, user, a):
        if a is None:
            return []

        def feature(asked: Asked) -> Label:
            services.set_app_featured(a, asked.user, not a.featured)
            return Label("Saved.")

        def suspend(asked: Asked) -> Label:
            services.set_app_suspended(a, asked.user, not a.suspended, "" if a.suspended else asked["reason"])
            return Label("The app is back in the store.") if not a.suspended else Label("The app is suspended.")
        return [Act("unfeature", Label("Take it from the editor's picks"), feature, "apps.feature") if a.featured else Act("feature", Label("Make it an editor's pick"), feature, "apps.feature"),
                Act("reinstate", Label("Put it back into the store"), suspend, "apps.suspend", (), Label("The app is in the store again, as it was."), "main") if a.suspended else
                Act("suspend", Label("Suspend"), suspend, "apps.suspend", (Field("reason", Label("Reason"), LINES, required=True, most=2000),), Label("The app leaves the store. The publisher reads the reason."), "danger")]

