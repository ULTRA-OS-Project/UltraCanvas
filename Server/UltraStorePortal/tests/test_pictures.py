"""The store's pictures as they are published (store/pictures.py): WebP and
AVIF at the layouts' sizes in place of the PNG or JPEG uploaded, the pages'
<picture> elements, the detail view's links, the catalog's variants, and the
command that converts what was uploaded before."""

from __future__ import annotations

import io
import re
from pathlib import Path

from django.core.files.base import ContentFile
from django.core.management import call_command
from django.test import override_settings
from PIL import Image, features

from ultrastore_portal.shops.models import ProductImage
from ultrastore_portal.store import pictures
from ultrastore_portal.store.models import App, Screenshot

from .test_portal import PortalCase, picture
from .test_shops import ShopCase

FORMATS = {"webp", "avif"} if features.check("avif") else {"webp"}


def files_under(folder: Path) -> list[Path]:
    return sorted(p for p in folder.rglob("*") if p.is_file())


class WidthTests(PortalCase):
    def test_the_widths_are_the_slots_never_above_the_picture(self):
        self.assertEqual(pictures.widths(pictures.ICON, 1024, 1024), list(pictures.ICON_WIDTHS))
        # A small icon: the slots below it and its own width; 192 is close to 200 and left out.
        self.assertEqual(pictures.widths(pictures.ICON, 200, 200), [48, 64, 72, 96, 128, 144, 160, 200])
        # A 16:10 screenshot: the strip's heights as widths, the hero's and the detail view's widths.
        shot = pictures.widths(pictures.SHOT, 1920, 1200)
        self.assertEqual(shot[-1], 1920)
        for height in pictures.SHOT_HEIGHTS:   # each strip height has a file within the closeness of its width
            wanted = round(height * 1.6)
            self.assertTrue(any(wanted <= w <= wanted / (1 - pictures.CLOSE) for w in shot), (height, shot))
        self.assertIn(1920, shot)
        self.assertTrue(all(b > a * (1 + pictures.CLOSE * 0.9) for a, b in zip(shot, shot[1:])), shot)
        self.assertEqual(pictures.widths(pictures.SHOT, 400, 300)[-1], 400)
        self.assertEqual(pictures.widths(pictures.SHOT, 0, 300), [])


class ConvertTests(PortalCase):
    def setUp(self):
        super().setUp()
        self.publisher = self.make_publisher()
        self.media = self.folder / "media"

    def test_an_upload_is_kept_as_webp_with_its_variants_and_no_png_is_left(self):
        app = self.make_app(self.publisher)
        names = [p.name for p in files_under(self.media)]
        self.assertFalse([n for n in names if n.endswith((".png", ".jpg"))], names)
        self.assertTrue(app.icon.name.endswith(".webp"))
        record = app.icon_variants
        self.assertEqual((record["of"], record["width"], record["height"]), (app.icon.name, 256, 256))
        self.assertEqual({f["format"] for f in record["files"]}, FORMATS)
        self.assertEqual(sorted({f["width"] for f in record["files"]}), pictures.widths(pictures.ICON, 256, 256))
        for item in record["files"]:
            with Image.open(self.media / item["name"]) as image:
                self.assertEqual((image.format, image.size), ({"webp": "WEBP", "avif": "AVIF"}[item["format"]], (item["width"], item["height"])))
        # The widest WebP is the master itself, not a second copy of it.
        widest = [f for f in record["files"] if f["format"] == "webp"][-1]
        self.assertEqual(widest["name"], app.icon.name)
        shot = app.screenshots.get()
        self.assertTrue(shot.image.name.endswith(".webp"))
        self.assertEqual((shot.variants["width"], shot.variants["height"]), (640, 400))
        self.assertTrue(pictures.current(shot.image, shot.variants))

    def test_a_transparent_icon_keeps_its_alpha_and_a_screenshot_loses_it(self):
        app = App(app_id="org.acme.alpha", publisher=self.publisher, name="Alpha")
        out = io.BytesIO()
        Image.new("RGBA", (256, 256), (37, 99, 235, 0)).save(out, "PNG")
        app.icon.save("icon.png", ContentFile(out.getvalue()), save=True)
        with Image.open(self.media / app.icon.name) as image:
            self.assertIn("A", image.getbands())
        shot = app.screenshots.create(position=1)
        out = io.BytesIO()
        Image.new("RGBA", (640, 400), (0, 0, 0, 0)).save(out, "PNG")
        shot.image.save("shot.png", ContentFile(out.getvalue()), save=True)
        with Image.open(self.media / shot.image.name) as image:
            self.assertEqual(image.getbands(), ("R", "G", "B"))
            self.assertEqual(image.convert("RGB").getpixel((0, 0)), (255, 255, 255))   # shown on white

    def test_a_large_screenshot_is_fitted_into_the_largest_size_and_has_its_detail_sizes(self):
        app = self.make_app(self.publisher)
        shot = app.screenshots.create(position=2)
        shot.image.save("big.png", picture(3840, 2400), save=True)
        self.assertEqual((shot.variants["width"], shot.variants["height"]), (1920, 1200))   # 1920 x 1440 at most
        widths = {f["width"] for f in shot.variants["files"]}
        self.assertTrue({1280, 1920} <= widths, widths)
        self.assertEqual(max(f["height"] for f in shot.variants["files"]), 1200)
        # A portrait picture is bounded by the height.
        tall = app.screenshots.create(position=3)
        tall.image.save("tall.png", picture(1440, 3120), save=True)
        self.assertEqual((tall.variants["width"], tall.variants["height"]), (665, 1440))
        with override_settings(MAX_PICTURE_WIDTH=1280, MAX_PICTURE_HEIGHT=800):
            small = app.screenshots.create(position=4)
            small.image.save("small.png", picture(3840, 2400), save=True)
        self.assertEqual((small.variants["width"], small.variants["height"]), (1280, 800))
        with Image.open(self.media / small.image.name) as master:
            self.assertEqual(master.size, (1280, 800))

    def test_a_file_that_does_not_decode_is_left_as_it_is(self):
        app = self.make_app(self.publisher)
        shot = app.screenshots.create(position=2)
        shot.image.save("broken.png", ContentFile(b"not a picture"), save=True)
        self.assertEqual(shot.variants, {})
        self.assertTrue(shot.image.name.endswith(".png"))
        self.assertFalse(shot.picture.variants)
        self.assertEqual(shot.picture.largest(), shot.image.url)   # the page shows the file itself

    def test_a_screenshot_removed_takes_its_files_along(self):
        app = self.make_app(self.publisher)
        shot = app.screenshots.get()
        names = [shot.image.name] + [f["name"] for f in shot.variants["files"]]
        self.assertTrue(all((self.media / n).exists() for n in names))
        shot.delete()
        self.assertFalse([n for n in names if (self.media / n).exists()])

    def test_the_command_converts_what_was_uploaded_before(self):
        app = self.make_app(self.publisher)
        # A listing from before the variants: a PNG and no record.
        legacy = "apps/org.acme.myapp/icon-legacy.png"
        (self.media / legacy).parent.mkdir(parents=True, exist_ok=True)
        (self.media / legacy).write_bytes(picture(512, 512).read())
        App.objects.filter(pk=app.pk).update(icon=legacy, icon_variants={})
        Screenshot.objects.filter(app=app).update(variants={})
        out = io.StringIO()
        call_command("pictures", stdout=out)
        self.assertIn("2 pictures converted", out.getvalue())
        app.refresh_from_db()
        self.assertEqual(app.icon.name, "apps/org.acme.myapp/icon-legacy.webp")
        self.assertFalse((self.media / legacy).exists())
        self.assertTrue(pictures.current(app.icon, app.icon_variants))
        # Run again: nothing left to do; --again makes the variants anew and keeps the master.
        out = io.StringIO()
        call_command("pictures", stdout=out)
        self.assertIn("0 pictures converted", out.getvalue())
        out = io.StringIO()
        call_command("pictures", "--again", stdout=out)
        self.assertIn("2 pictures converted", out.getvalue())
        app.refresh_from_db()
        self.assertEqual(app.icon.name, "apps/org.acme.myapp/icon-legacy.webp")


class PageTests(PortalCase):
    def setUp(self):
        super().setUp()
        self.publisher = self.make_publisher()
        self.app = self.make_app(self.publisher)
        self.make_release(self.app)

    def test_the_app_page_draws_pictures_at_the_slots_sizes_and_links_the_detail_view(self):
        page = self.client.get(f"/apps/{self.app.app_id}/").content.decode()
        self.assertNotIn(".png", page)
        self.assertNotIn(".jpg", page)
        # The icon: a <picture> with the formats, sized for its 160 px slot.
        self.assertIn('<picture class="pic">', page)
        if "avif" in FORMATS:
            self.assertIn('type="image/avif"', page)
        self.assertIn('type="image/webp"', page)
        self.assertIn('sizes="160px"', page)
        self.assertRegex(page, r'<img src="[^"]+-160\.webp" alt="" class="app-icon s160" width="160" height="160"')
        # The strip: 340 px high (220 under 800 px), the width from the picture's 16:10.
        self.assertIn('sizes="(max-width: 800px) 352px, 544px"', page)
        self.assertIn('width="544" height="340"', page)
        # The detail view: the link opens the widest WebP and names the srcsets.
        shot = self.app.screenshots.get()
        self.assertIn(f'href="{shot.image.url}" data-zoom=""', page)
        self.assertIn('data-zoom-webp="', page)
        self.assertIn('data-zoom-width="640" data-zoom-height="400"', page)
        self.assertIn("data-zoom-group", page)
        # The page's preview picture for a shared link is WebP too.
        self.assertRegex(page, r'<meta property="og:image" content="https://store\.ultraos\.eu/media/apps/org\.acme\.myapp/icon-[0-9a-f]+(-\d+)?\.webp">')

    def test_the_front_page_and_the_console_draw_no_png(self):
        self.assertNotIn(".png", self.client.get("/").content.decode())
        self.sign_in("dev@example.org")
        for url in (f"/console/apps/{self.app.app_id}/", f"/console/apps/{self.app.app_id}/listing/", "/console/"):
            page = self.client.get(url).content.decode()
            self.assertNotIn(".png", page, url)
        listing = self.client.get(f"/console/apps/{self.app.app_id}/listing/").content.decode()
        self.assertIn("data-zoom-group", listing)   # the console's thumbnails open the detail view too
        self.assertIn('width="208" height="130"', listing)

    def test_the_catalog_names_webp_and_carries_the_variants(self):
        entry = self.catalog()["apps"][0]
        self.assertTrue(entry["icon"].endswith(".webp"), entry["icon"])
        self.assertTrue(all(url.endswith(".webp") for url in entry["screenshots"]), entry["screenshots"])
        self.assertEqual({v["format"] for v in entry["icon_variants"]}, FORMATS)
        self.assertTrue(all(v["url"].startswith("https://store.ultraos.eu/media/") for v in entry["icon_variants"]))
        self.assertTrue(all(set(v) == {"format", "width", "height", "url"} and v["height"] == v["width"] for v in entry["icon_variants"]))
        self.assertEqual(len(entry["screenshot_variants"]), len(entry["screenshots"]))
        # The icon is the smallest WebP at least 256 wide: here the 256 px master.
        self.assertIn(f"/media/{self.app.icon.name}", entry["icon"])


class GalleryTests(ShopCase):
    def test_a_products_gallery_shows_one_picture_and_opens_the_detail_view(self):
        lamp = self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", stock=8, delivery_price="4.90")
        for n in range(2):
            ProductImage.objects.create(product=lamp, image=ContentFile(picture(900, 900).read(), name=f"pic{n}.png"), position=n + 1)
        page = self.client.get(lamp.get_absolute_url()).content.decode()
        self.assertNotIn(".png", page)
        self.assertIn("data-gallery", page)
        self.assertEqual(page.count('class="gallery-main"'), 3)   # the cover and the two pictures
        self.assertEqual(len(re.findall(r'class="gallery-main"[^>]*\bhidden\b', page)), 2)   # only the cover is shown
        self.assertEqual(page.count("data-gallery-thumb"), 3)
        self.assertIn('sizes="72px"', page)
        image = lamp.images.first()
        names = [image.image.name] + [f["name"] for f in image.variants["files"]]
        self.assertTrue(names[0].endswith(".webp"))
        image.delete()
        self.assertFalse([n for n in names if (self.folder / "media" / n).exists()])

    def test_the_shops_cards_are_drawn_from_the_variants(self):
        self.make_product(self.acme, "goods", "org.acme.lamp", "Aura lamp", "40.00", genre="home", stock=8, delivery_price="4.90")
        page = self.client.get("/market/").content.decode()
        self.assertNotIn(".png", page)
        self.assertIn('class="cover"', page)
        self.assertIn("(min-width: 1400px) 264px", page)


class NoAvifTests(PortalCase):
    def test_without_avif_the_pictures_are_webp_alone(self):
        original = pictures.has_avif
        pictures.has_avif = lambda: False
        self.addCleanup(setattr, pictures, "has_avif", original)
        app = self.make_app(self.make_publisher())
        self.make_release(app)
        self.assertEqual({f["format"] for f in app.icon_variants["files"]}, {"webp"})
        page = self.client.get(f"/apps/{app.app_id}/")
        self.assertContains(page, 'type="image/webp"')
        self.assertNotContains(page, "image/avif")

