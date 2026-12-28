"""ultrastore-portal pictures [--again]: every icon, screenshot and shop
picture as the pages publish it (store/pictures.py) - a WebP master in place
of the upload, AVIF and WebP at the layouts' sizes. Run once after the
upgrade that brought the variants, for what was uploaded before; a picture
saved since is converted when it is saved. --again converts every picture
anew (after the sizes changed). The catalog is published afterwards, since
it names the new files."""

from django.core.management.base import BaseCommand

from ultrastore_portal.promote.models import DirectAd
from ultrastore_portal.shops.models import ProductImage
from ultrastore_portal.store import catalog, pictures
from ultrastore_portal.store.models import App, Screenshot


class Command(BaseCommand):
    help = "Convert the store's pictures to WebP and AVIF at the layouts' sizes (--again: all of them, not only the new)."

    def add_arguments(self, parser):
        parser.add_argument("--again", action="store_true", help="Convert every picture, also those converted already.")

    def handle(self, *args, again: bool = False, **options):
        jobs = [
            (App.objects.exclude(icon=""), "icon", "icon_variants", pictures.ICON),
            (Screenshot.objects.all(), "image", "variants", pictures.SHOT),
            (ProductImage.objects.all(), "image", "variants", pictures.PICTURE),
            (DirectAd.objects.all(), "image", "variants", pictures.PICTURE),
        ]
        converted = failed = 0
        for queryset, field, record, kind in jobs:
            for item in queryset.iterator():
                if again:
                    setattr(item, record, {})
                if not getattr(item, field) or pictures.current(getattr(item, field), getattr(item, record)):
                    continue
                if pictures.prepare(item, field, record, kind, remaster=not again):
                    converted += 1
                else:
                    failed += 1
                    self.stderr.write(f"not converted: {getattr(item, field).name}")
        self.stdout.write(f"{converted} pictures converted, {failed} could not be read")
        if converted:
            snapshot, made = catalog.publish_catalog(None)
            self.stdout.write(f"catalog {snapshot.sequence} {'published' if made else 'unchanged'}")
