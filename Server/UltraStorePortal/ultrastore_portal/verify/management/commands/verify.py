"""ultrastore-portal verify ...: UltraVerify from the command line.

    verify maintain          papers and pictures past their days deleted, and looked for: one that
                             is left is an error, and the command fails; cases nobody answers lapsed,
                             VAT ids and domains looked up again before their proof ends,
                             confirmations that end soon put before an operator, and the
                             publishers that are not verified yet reminded (the daily run)
    verify check             what is switched on without what belongs to it
    verify vat DE123456789 [name]
                             what VIES says of a VAT id - to see, after setting up, that
                             the service is reached and its answer is understood
    verify domain example.org
                             what a website's /.well-known/ultraverify.txt says
"""

import json

from django.core.management.base import BaseCommand, CommandError

from ultrastore_portal.store import verification
from ultrastore_portal.verify import services
from ultrastore_portal.verify.methods import domain as domains
from ultrastore_portal.verify.methods import vies
from ultrastore_portal.verify.models import Organisation


class Command(BaseCommand):
    help = "UltraVerify: the daily maintenance, what is missing, and a VAT id or a website looked up by hand."

    def add_arguments(self, parser):
        sub = parser.add_subparsers(dest="what", required=True)
        sub.add_parser("maintain")
        sub.add_parser("check")
        vat = sub.add_parser("vat")
        vat.add_argument("vat_id")
        vat.add_argument("name", nargs="?", default="")
        sub.add_parser("domain").add_argument("domain")

    def handle(self, *args, what: str, **options):
        if not services.enabled() and (what == "check" or what == "maintain" and not services.papers_there()):
            raise CommandError("UltraVerify is off (ULTRASTORE_PORTAL_VERIFY)")
        getattr(self, what)(**{key: options[key] for key in ("vat_id", "name", "domain") if key in options})

    def maintain(self):
        done = services.maintain()
        told = verification.remind()
        self.stdout.write(f"{done['papers']} paper(s) deleted, {done['lapsed']} case(s) lapsed, {done['looked_up']} looked up again, {done['ended']} proof(s) ended, "
                          f"{done['renewals']} confirmation(s) to look at again, {told} publisher(s) reminded")
        if done["left"]:
            raise CommandError(f"{done['left']} paper(s) or picture(s) should be deleted and are not: the log names them")

    def check(self):
        missing = services.missing()
        for text in missing:
            self.stdout.write(text)
        if not missing:
            self.stdout.write("Everything UltraVerify needs is there.")

    def vat(self, vat_id: str, name: str):
        cleaned = vies.clean(vat_id)
        if not cleaned:
            raise CommandError("That is no VAT id of the EU")
        said = vies.ask(cleaned)
        self.stdout.write(json.dumps(said, indent=1, ensure_ascii=False) if said is not None else "no answer (the log says why)")
        state = vies.read(said, Organisation(vat_id=cleaned, name=name))["state"]
        self.stdout.write(f"understood as: {state} - {vies.TEXTS[state]}")

    def domain(self, domain: str):
        cleaned = domains.clean(domain)
        if not cleaned:
            raise CommandError("That is no domain")
        for host in (cleaned, "www." + cleaned):
            try:
                self.stdout.write(f"{host}:\n{domains.fetch(host)}")
            except domains.NotReached as refused:
                self.stdout.write(f"{host}: {refused}")
