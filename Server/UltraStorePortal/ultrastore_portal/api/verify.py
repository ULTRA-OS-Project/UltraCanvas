"""UltraVerify's JSON service: what everybody may know of a confirmed
organisation.

    GET /v1/verify/organisations/<id>   200 the public page's facts; 404 when it is not
                                        confirmed today - never was, or not any more

What is private - the checks of an account, asking for one - comes with the
application (Docs/Research/UltraVerifyDesignProposal.md, phase 2) and is on
the pages until then.

Version: 0.1.0
"""

from __future__ import annotations

from django.http import JsonResponse
from django.views.decorators.http import require_safe

from ..verify import services


@require_safe
def organisation(request, public_id: str):
    shown = services.mark(public_id)
    if shown is None:
        response = JsonResponse({"error": "not_confirmed", "error_description": "No organisation with this id is confirmed today."}, status=404)
    else:
        response = JsonResponse(shown)
        response["Cache-Control"] = "public, max-age=300"
    response["Access-Control-Allow-Origin"] = "*"
    return response
