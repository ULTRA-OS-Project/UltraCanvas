"""What the store has to do whether anybody is there or not: every module's
own maintenance in one daily run, and last month's payouts in one monthly
run, for the two timers in deploy/ (`ultrastore-portal maintain`, and with
--monthly).

Each part is the command it always was - `accounts maintain`, `money
payouts` and the rest still run on their own - and safe to run again. A part
that fails is written to the log and named at the end; the others run all the
same: a storage that does not answer must not keep an affiliate's payout from
being made up. When a run was and what failed in it is kept, so that the
operator's first page can say that nothing has run for days.

Version: 0.35.0 - UltraVerify's
Version: 0.30.0
"""

from __future__ import annotations

import datetime as dt
import io
import json
import logging

from django.conf import settings
from django.core.management import call_command
from django.db import close_old_connections, connection
from django.utils import timezone

from .models import Setting

log = logging.getLogger(__name__)

DAILY, MONTHLY = "daily", "monthly"
PARTS = {
    # Money first, what is only tidied up last.
    DAILY: [("money", "maintain"), ("affiliates", "maintain"), ("shops", "remind"), ("accounts", "maintain"), ("storage", "maintain"),
            ("reviews", "maintain"), ("oidc", "cleanup"), ("promote", "cleanup"), ("verify", "maintain")],
    # Made out for the operator, who pays them: no money moves.
    MONTHLY: [("money", "payouts"), ("affiliates", "payouts")],
}
LATE = dt.timedelta(hours=48)   # a day left out is no alarm yet


def parts(which: str) -> list[tuple[str, str]]:
    """The parts this store has: without a bucket there is no storage to
    look after, and no check while UltraVerify is off - but what was sent to
    it before is deleted in time."""
    from ..storage import objects
    from ..verify import services as verify

    here = {"storage": lambda: not objects.missing_settings(), "verify": lambda: settings.VERIFY or verify.papers_there()}
    return [part for part in PARTS[which] if part[0] not in here or here[part[0]]()]


def run(which: str = DAILY, say=lambda line: None) -> list[str]:
    """Every part, one after the other; the names of those that failed."""
    failed = []
    for command, what in parts(which):
        name, said = f"{command} {what}", io.StringIO()
        if not connection.in_atomic_block:   # there it is somebody else's to close
            close_old_connections()   # one the part before lost is not the next one's
        try:
            call_command(command, what, stdout=said)
        except Exception as error:   # noqa: BLE001 - whatever it is, the other parts are still to be done
            log.exception("%s failed", name)
            failed.append(name)
            say(f"{name}: FAILED: {error}")
            continue
        for line in said.getvalue().splitlines():
            say(f"{name}: {line}")
    Setting.objects.update_or_create(key="upkeep." + which, defaults={"value": json.dumps({"at": timezone.now().isoformat(), "failed": failed})})
    return failed


def last(which: str) -> dict | None:
    row = Setting.objects.filter(key="upkeep." + which).first()
    kept = json.loads(row.value) if row is not None else None
    return {"at": dt.datetime.fromisoformat(kept["at"]), "failed": kept["failed"]} if kept else None


def trouble() -> dict | None:
    """What the operator has to know: that there was no daily run for two
    days (`last` is None: never one), and what failed in the last run of
    either kind. None: all is well. That no monthly run ever was is no
    trouble: the operator may make the payouts out on the payout pages."""
    daily, monthly = last(DAILY), last(MONTHLY)
    late = daily is None or timezone.now() - daily["at"] > LATE
    failed = [{"unit": f"ultrastore-portal-{unit}", "at": run_["at"], "parts": run_["failed"]}
              for unit, run_ in [(DAILY, daily), ("payouts", monthly)] if run_ and run_["failed"]]
    return {"late": late, "last": daily and daily["at"], "failed": failed} if late or failed else None
