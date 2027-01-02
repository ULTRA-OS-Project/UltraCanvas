"""Every label of the desk: the words of the portal's own that
UltraAdminSupport shows in its reader's language. `manage.py desk_texts`
writes them into the application's source (Apps/UltraAdminSupport/ui/
DeskTexts.cpp), from where they go to the translators; tests/test_desk.py
says when that was forgotten.

Three sources: the labels written out in desk/*.py, the names of states and
kinds that the models and modules have, and what a check is told to do or
looks at, as the functions say it that the desk asks.
"""

from __future__ import annotations

import ast
import inspect
import textwrap
from pathlib import Path

from ..affiliates.models import AffiliatePayout, AffiliateProfile, AffiliateReport, Commission, Sanction
from ..billing.models import Payment, Payout
from ..promote import direct, listing_ads
from ..promote.models import AREA_NAMES, Campaign, DirectAd, Placement
from ..shops import constants as shops
from ..store import constants as store
from ..store.models import Publisher, PublisherMember, Release
from ..verify import constants as verify
from ..verify import services as checks
from ..verify.methods import vies
from ..verify.models import Case, Message, Proof, Representative

FOLDER = Path(__file__).parent


def written() -> set[str]:
    """The literals given to Label() in this folder."""
    found = set()
    for file in FOLDER.glob("*.py"):
        for node in ast.walk(ast.parse(file.read_text(encoding="utf-8"))):
            if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id == "Label":
                found |= _texts(node.args[0]) if node.args else set()
    return found


def _of(choices) -> set[str]:
    return {str(name) for _, name in choices}


def named() -> set[str]:
    """What a state, a kind or a check is called where it is at home."""
    found = set()
    for choices in (Publisher.STATES, Release.STATES, PublisherMember.ROLES, store.KINDS, shops.SHOPS, shops.CONDITIONS, AffiliateProfile.STATES, AffiliateProfile.DOCUMENTS, AffiliateReport.STATES, AffiliatePayout.STATES,
                    Commission.STATES, Sanction.KINDS, Payout.STATES, Payment.KINDS, Campaign.STATES, DirectAd.STATES, Placement.STATES, AREA_NAMES.items(), Case.STATES, Case.PURPOSES, Proof.KINDS, Message.KINDS,
                    Representative.BASES, verify.KIND_CHOICES, verify.DOCUMENTS):
        found |= _of(choices)
    for kind in verify.KINDS.values():
        found |= {kind.exists, kind.acts}
    for sources in verify.SOURCES.values():
        found |= {name for name, _ in sources}
    return found | set(vies.TEXTS.values()) | set(checks.HOW_CHECKED.values()) | {"Advertiser, no shop"}


def _nodes(function):
    return ast.walk(ast.parse(textwrap.dedent(inspect.getsource(function))))


def _texts(node: ast.expr | None) -> set[str]:
    """A literal, or the two of a condition."""
    if isinstance(node, ast.IfExp):
        return _texts(node.body) | _texts(node.orelse)
    return {node.value} if isinstance(node, ast.Constant) and isinstance(node.value, str) and node.value else set()


def told() -> set[str]:
    """What is to be done in a check, its questions, and what is looked at in an ad."""
    found = set()
    for node in _nodes(checks.todo):
        if isinstance(node, ast.Assign) and isinstance(node.targets[0], ast.Subscript):
            found |= _texts(node.value)
    for node in _nodes(checks.questions):
        if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id == "Question":
            found |= _texts(node.args[1]) | _texts(node.args[4])
        elif isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute) and isinstance(node.func.value, ast.Name) and node.func.value.id == "missing":
            found |= _texts(node.args[0])
    for function in (direct.checks, listing_ads.checks):
        for node in _nodes(function):
            if isinstance(node, ast.Tuple) and len(node.elts) == 3:
                found |= _texts(node.elts[1])
    for node in _nodes(checks.similar):
        if isinstance(node, ast.Tuple) and len(node.elts) == 2:
            found |= _texts(node.elts[1])
    return found


def labels() -> set[str]:
    return (written() | told()) - named()


def every() -> list[str]:
    return sorted(labels() | named())

