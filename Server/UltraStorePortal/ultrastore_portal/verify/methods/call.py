"""A video call: an operator sees the person and the document together, and
writes down what the document says (person.py). That is *met*.

Nothing of the call is recorded.
"""

from __future__ import annotations

from ..models import Proof
from . import person
from .base import Answer, Method


class CallMethod(Method):
    key, name, gives = "call", "A video call", Proof.IDENTITY

    def answer(self, given: dict, *, organisation=None, case=None) -> Answer:
        return person.read(given, Proof.MET, case.youngest)
