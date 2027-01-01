"""The ways to establish something, one module each behind one interface
(base.py), as the payment providers are (billing/providers/):

    letter     a code sent by post to the address in the record   -> address
    domain     a file on the organisation's own website           -> domain
    vies       the EU's service for VAT ids                        -> vat
    document   a paper sent in, for an operator to look at         (decides nothing by itself)
    call       a video call with an operator                       -> identity, *met*
    picture    a picture of the document an operator looks at      -> identity, *seen*
    phone      a code by text message                              -> phone

One more - the EU's identity wallet, a university's own sign-in - is one more
module with its class in METHODS, and its settings.

Version: 0.2.0 - picture, phone
Version: 0.1.0
"""

from __future__ import annotations

from .base import Answer, Method, months_from
from .call import CallMethod
from .document import DocumentMethod
from .domain import DomainMethod
from .letter import LetterMethod
from .phone import PhoneMethod
from .picture import PictureMethod
from .vies import ViesMethod

__all__ = ["Answer", "METHODS", "Method", "get", "months_from"]

METHODS: dict[str, Method] = {method.key: method for method in (
    LetterMethod(), DomainMethod(), ViesMethod(), DocumentMethod(), CallMethod(), PictureMethod(), PhoneMethod())}


def get(key: str) -> Method:
    return METHODS[key]
