"""python -m chatcube_relay.moderate - what the operator does about reports.

It opens the relay's own database (CHATCUBE_RELAY_DB), beside the running
relay: a blocked ID is signed out at once, and the connections it has open are
closed by the relay within seconds. Whoever is blocked, or owns a group that
is closed, is told why by e-mail when their address is confirmed - and a
blocked ID reads it when it tries to sign in; whoever made a report is told
what came of it."""

from __future__ import annotations

import argparse
import sys
import time

from .config import Settings
from .notify import Notifier
from .reports import REASONS, URGENT
from .store import Report, Store


def when(seconds: int | None) -> str:
    return time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime(seconds)) if seconds else "-"


class Moderation:
    def __init__(self, store: Store, notifier: Notifier, settings: Settings) -> None:
        self.store, self.notifier, self.settings = store, notifier, settings

    # ---- what there is ---------------------------------------------------------

    def name(self, user_id: str) -> str:
        """An ID as the operator reads it: with the name it goes by."""
        user = self.store.get_user(user_id)
        if user:
            return f"{user_id} ({user.display_name})"
        return f"{user_id} (deleted)" if self.store.deletion(user_id) else f"{user_id} (unknown)"

    def about(self, report: Report) -> str:
        parts = []
        if report.reported:
            parts.append("ID " + self.name(report.reported))
        if report.group_id:
            group = self.store.get_group(report.group_id)
            parts.append(f"group {report.group_id} ({group.title if group else 'deleted'})")
        return ", ".join(parts)

    def list(self, everything: bool = False) -> list[str]:
        reports = self.store.reports(everything)
        # What cannot wait is at the top.
        reports.sort(key=lambda r: (bool(r.decision), r.reason not in URGENT, r.created_at))
        lines = []
        for r in reports:
            state = f"[{r.decision}] " if r.decision else "[URGENT] " if r.reason in URGENT else ""
            lines.append(f"{r.report_id}  {when(r.created_at)}  {state}{REASONS.get(r.reason, r.reason)}  "
                         f"- {self.about(r)}")
        return lines or ["No reports are waiting."]

    def show(self, report_id: str) -> list[str]:
        r = self.store.get_report(report_id)
        if not r:
            return [f"No report {report_id}."]
        lines = [f"Report {r.report_id}, {when(r.created_at)}", f"Reason:   {REASONS.get(r.reason, r.reason)}",
                 f"About:    {self.about(r)}",
                 f"From:     {self.name(r.reporter) if r.reporter else '(deleted their ID since)'}"]
        if r.reported:
            before = len(self.store.reports(True, r.reported)) - 1
            lines.append(f"Reported before: {before} time(s)")
        if r.note:
            lines += ["In their words:", "  " + r.note.replace("\n", "\n  ")]
        if r.messages:
            lines.append("Messages they chose to show (their word for them - the relay cannot read messages):")
            for m in r.messages:
                sender = self.name(m["sender"]) if m.get("sender") else "?"
                kind = "" if m.get("kind", "text") == "text" else f"[{m['kind']}] "
                lines.append(f"  {when(m.get('at', 0) // 1000)}  {sender}: {kind}{m.get('text', '')}")
        if r.decision:
            lines.append(f"Decided:  {r.decision}, {when(r.decided_at)}" + (f" - {r.decided_why}" if r.decided_why else ""))
        return lines

    def blocked(self) -> list[str]:
        return [f"{user_id}  {when(at)}  {name}: {why or '(no reason kept)'}"
                for user_id, name, at, why in self.store.suspended()] or ["No ID is blocked."]

    # ---- what is done --------------------------------------------------------------

    def tell(self, user_id: str, subject: str, text: str) -> bool:
        contacts = self.store.get_contacts(user_id) if user_id else None
        if not contacts or not contacts.email_verified or not self.notifier.can_email:
            return False
        if self.settings.support_address:
            text += f"\n\nIf you think this is wrong, write to {self.settings.support_address}."
        return self.notifier.send_email(contacts.email, subject, text)

    def answer(self, report: Report, outcome: str) -> None:
        """Tells whoever made the report what came of it."""
        self.tell(report.reporter, f"ChatCube: your report {report.report_id}",
                  f"Thank you for your report {report.report_id} of {when(report.created_at)} "
                  f"({REASONS.get(report.reason, report.reason)}). A person looked at it. {outcome}")

    def decide(self, report_ids: list[str], decision: str, why: str, outcome: str) -> list[str]:
        lines = []
        for report_id in report_ids:
            report = self.store.get_report(report_id)
            if not report:
                lines.append(f"No report {report_id}.")
            elif not self.store.decide_report(report_id, decision, why):
                lines.append(f"{report_id} was decided already: {report.decision}.")
            else:
                self.answer(report, outcome)
                lines.append(f"{report_id}: {decision}.")
        return lines

    def dismiss(self, report_ids: list[str], why: str) -> list[str]:
        return self.decide(report_ids, "dismissed", why, "We found no breach of the terms of service."
                           + (f" {why}" if why else ""))

    def block(self, user_id: str, why: str) -> list[str]:
        if not self.store.suspend(user_id, why):
            return [f"No ID {user_id}."]
        told = self.tell(user_id, "ChatCube: your ID was blocked",
                         f"The operator of the ChatCube relay blocked your ChatCube ID: {why}\n\n"
                         "It signs in no more. Your chats stay on your devices.")
        lines = [f"{user_id} is blocked" + (", and was told by e-mail." if told
                                            else " (no confirmed e-mail address: it is told when it signs in).")]
        open_reports = [r.report_id for r in self.store.reports(False, user_id)]
        return lines + self.decide(open_reports, "ID blocked", why, "The ChatCube ID was blocked.")

    def unblock(self, user_id: str) -> list[str]:
        if not self.store.unsuspend(user_id):
            return [f"{user_id} is not blocked."]
        self.tell(user_id, "ChatCube: your ID works again",
                  "The operator of the ChatCube relay lifted the block on your ChatCube ID. ChatCube signs in again.")
        return [f"{user_id} is let in again."]

    def close_group(self, group_id: str, why: str) -> list[str]:
        group = self.store.get_group(group_id)
        if not group or not self.store.set_group_state(group_id, "closed", why):
            return [f"No group {group_id}."]
        told = self.tell(group.owner, f"ChatCube: your group {group.title} was closed",
                         f"The operator of the ChatCube relay closed your group {group.title}: {why}\n\n"
                         "Nothing is sent in it any more, and nobody joins it.")
        lines = [f"The group {group.title} is closed" + (", and its owner was told by e-mail." if told else ".")]
        open_reports = [r.report_id for r in self.store.reports() if r.group_id == group_id]
        return lines + self.decide(open_reports, "group closed", why, "The group was closed.")

    def open_group(self, group_id: str) -> list[str]:
        group = self.store.get_group(group_id)
        if not group or group.state != "closed":
            return [f"{group_id} is no closed group."]
        self.store.set_group_state(group_id, "")
        return [f"The group {group.title} is open again."]


def main(arguments: list[str] | None = None, settings: Settings | None = None) -> int:
    parser = argparse.ArgumentParser(prog="python -m chatcube_relay.moderate",
                                     description="Reports, and what the operator of the relay does about them.")
    commands = parser.add_subparsers(dest="command", required=True)
    listing = commands.add_parser("reports", help="the reports nobody decided yet, urgent ones first")
    listing.add_argument("--all", action="store_true", help="the decided ones too")
    commands.add_parser("show", help="one report, with what the reporter wrote").add_argument("report")
    dismiss = commands.add_parser("dismiss", help="close reports that found no breach")
    dismiss.add_argument("report", nargs="+")
    dismiss.add_argument("--why", default="", help="told to whoever made the report")
    block = commands.add_parser("block", help="let an ID in no more; closes the open reports about it")
    block.add_argument("id")
    block.add_argument("--why", required=True, help="told to the owner of the ID")
    commands.add_parser("unblock", help="let a blocked ID in again").add_argument("id")
    commands.add_parser("blocked", help="the blocked IDs")
    close = commands.add_parser("close-group", help="close a group: nothing is sent in it, nobody joins")
    close.add_argument("group")
    close.add_argument("--why", required=True, help="told to the group's owner and shown to its members")
    commands.add_parser("open-group", help="open a closed group again").add_argument("group")
    asked = parser.parse_args(arguments)

    settings = settings or Settings.from_environment()
    store = Store(settings.database)
    try:
        do = Moderation(store, Notifier(settings), settings)
        lines = {"reports": lambda: do.list(asked.all), "show": lambda: do.show(asked.report),
                 "dismiss": lambda: do.dismiss(asked.report, asked.why), "block": lambda: do.block(asked.id, asked.why),
                 "unblock": lambda: do.unblock(asked.id), "blocked": do.blocked,
                 "close-group": lambda: do.close_group(asked.group, asked.why),
                 "open-group": lambda: do.open_group(asked.group)}[asked.command]()
    finally:
        store.close()
    print("\n".join(lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
