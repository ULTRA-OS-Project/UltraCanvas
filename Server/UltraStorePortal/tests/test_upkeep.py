"""The daily maintenance and the monthly payouts as the timers start them
(store/upkeep.py, `ultrastore-portal maintain`), and the timers' files in
deploy/."""

from __future__ import annotations

import configparser
import datetime as dt
import io
import re
from pathlib import Path
from unittest import mock

from django.core.management import CommandError, call_command, get_commands, load_command_class
from django.test import SimpleTestCase, override_settings
from django.utils import timezone

from ultrastore_portal.affiliates import services as affiliates
from ultrastore_portal.affiliates.models import AffiliatePayout, Commission
from ultrastore_portal.billing.models import Payment, Payout
from ultrastore_portal.promote import services as promote
from ultrastore_portal.store import upkeep
from ultrastore_portal.store.models import Setting

from .test_affiliates import AffiliateCase
from .test_storage import CONNECTED

DEPLOY = Path(__file__).resolve().parent.parent / "deploy"


@override_settings(PAYOUT_HOLD_DAYS=0)
class UpkeepTests(AffiliateCase):
    def maintain(self, *args) -> str:
        out = io.StringIO()
        call_command("maintain", *args, stdout=out)
        return out.getvalue()

    def sold(self) -> Commission:
        """A sale through anna's link whose days are over."""
        self.follow("anna")
        self.buy()
        Commission.objects.update(approve_after=timezone.localdate())
        return Commission.objects.get()

    def test_one_run_does_every_modules_part(self):
        line = self.sold()
        said = self.maintain()
        line.refresh_from_db()
        self.assertEqual(line.state, "approved")
        self.assertIn("affiliates maintain: 1 commission(s) approved", said)
        self.assertEqual([said.count(f"{name}: ") > 0 for name in ("money maintain", "accounts maintain", "oidc cleanup", "promote cleanup")], [True] * 4)
        self.assertNotIn("storage", said)                                          # there is no bucket here
        with override_settings(**CONNECTED):
            self.assertIn("storage maintain: 0 unfinished upload(s) ended", self.maintain())
        self.assertIn("affiliates maintain: 0 commission(s) approved", self.maintain())   # again: nothing twice

    def test_a_part_that_fails_keeps_no_other_from_running_and_is_reported(self):
        line = self.sold()
        self.sign_in("operator@example.org")
        out = io.StringIO()
        with mock.patch.object(promote, "cleanup", side_effect=RuntimeError("no such table")), \
                mock.patch("ultrastore_portal.billing.services.end_due", side_effect=RuntimeError("the provider is away")), \
                self.assertLogs("ultrastore_portal.store.upkeep", "ERROR") as log, self.assertRaises(CommandError) as failed:
            call_command("maintain", stdout=out)
        self.assertIn("Failed: money maintain, promote cleanup.", str(failed.exception))
        self.assertIn("money maintain: FAILED: the provider is away", out.getvalue())
        self.assertIn("Traceback", log.output[0])
        line.refresh_from_db()
        self.assertEqual(line.state, "approved")                                   # what came after the first failure
        page = self.client.get("/operator/")
        self.assertContains(page, "money maintain, promote cleanup. The other parts are done.")
        self.assertContains(page, "journalctl -u ultrastore-portal-daily")
        self.assertNotContains(page, "is not running")
        self.maintain()
        self.assertNotContains(self.client.get("/operator/"), "journalctl")        # the next run went well

    def test_the_operator_is_told_when_nothing_runs(self):
        self.sign_in("operator@example.org")
        page = self.client.get("/operator/")
        self.assertContains(page, "The daily maintenance is not running</b>: it never has.")
        self.assertContains(page, "systemctl enable --now ultrastore-portal-daily.timer")
        self.maintain()
        self.assertNotContains(self.client.get("/operator/"), "not running")
        now = timezone.now()
        with mock.patch("django.utils.timezone.now", return_value=now + dt.timedelta(hours=47)):   # a day left out is no alarm yet
            self.assertIsNone(upkeep.trouble())
        with mock.patch("django.utils.timezone.now", return_value=now + dt.timedelta(hours=49)):
            self.assertTrue(upkeep.trouble()["late"])

    def test_the_monthly_run_makes_last_months_payouts_out_and_moves_no_money(self):
        self.sold()
        self.maintain()
        last_month = affiliates.default_until()
        Commission.objects.update(approved_on=last_month)
        Payment.objects.update(at=timezone.now() - dt.timedelta(days=32))
        said = self.maintain("--monthly")
        payout = AffiliatePayout.objects.get()
        self.assertEqual((payout.state, payout.until), ("open", last_month))
        self.assertEqual(Payout.objects.get().state, "open")
        self.assertIn("money payouts: 1 payout(s) made", said)
        self.assertIn("affiliates payouts: 1 payout(s) made", said)
        self.assertNotIn("maintain", said)
        self.maintain("--monthly")                                                 # again: nothing twice
        self.assertEqual((AffiliatePayout.objects.count(), Payout.objects.count()), (1, 1))
        self.assertEqual(Setting.objects.filter(key__startswith="upkeep.").count(), 2)


class TimerFileTests(SimpleTestCase):
    """The unit files name what is there."""

    def unit(self, name: str) -> configparser.RawConfigParser:
        parser = configparser.RawConfigParser(strict=False)
        parser.optionxform = str
        parser.read(DEPLOY / name)
        return parser

    def test_each_timer_starts_a_service_that_starts_a_command_of_ours(self):
        portal = self.unit("ultrastore-portal.service")["Service"]
        timers = sorted(path.name for path in DEPLOY.glob("*.timer"))
        self.assertEqual(timers, ["ultrastore-portal-daily.timer", "ultrastore-portal-mail.timer", "ultrastore-portal-payouts.timer"])
        for name in timers:
            with self.subTest(name):
                timer = self.unit(name)
                self.assertEqual(timer["Install"]["WantedBy"], "timers.target")
                if name == "ultrastore-portal-mail.timer":      # every few minutes, whatever the time is
                    self.assertEqual(timer["Timer"]["OnUnitInactiveSec"], "5min")
                else:
                    self.assertEqual(timer["Timer"]["Persistent"], "true")
                    self.assertTrue(timer["Timer"]["OnCalendar"].endswith(" UTC"))     # the day the portal reckons with
                service = self.unit(name.replace(".timer", ".service"))["Service"]
                self.assertEqual(service["Type"], "oneshot")
                for key in ("User", "Group", "EnvironmentFile", "WorkingDirectory", "ReadWritePaths", "ProtectSystem"):
                    self.assertEqual(service[key], portal[key], key)
                program, command, *args = service["ExecStart"].split()
                self.assertEqual(program, "/opt/ultrastore-portal/.venv/bin/ultrastore-portal")
                load_command_class(get_commands()[command], command).create_parser(program, command).parse_args(args)

    def test_the_payouts_wait_for_the_days_maintenance(self):
        text = (DEPLOY / "ultrastore-portal-payouts.service").read_text(encoding="utf-8")
        for key in ("Wants", "After"):
            self.assertRegex(text, re.compile(rf"^{key}=.*\bultrastore-portal-daily\.service\b", re.M))
