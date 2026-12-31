"""UltraVerify's addresses: its pages, its JSON service, and its part of the
operator's pages. Where they are is said in urls.py (<root>/verify/) and in
urls_verify.py (a host of its own).

Version: 0.1.0
"""

from django.urls import path

from ..api import verify as verify_api
from ..web import operator_verify, verify

verify_patterns = ([
    path("", verify.home, name="home"),
    path("new/", verify.new, name="new"),
    path("identity/", verify.identity, name="identity"),
    path("identity/delete/", verify.identity_withdraw, name="identity_withdraw"),
    path("case/<slug:public_id>/", verify.case, name="case"),
    path("case/<slug:public_id>/paper/<int:pk>/delete/", verify.paper_remove, name="paper_remove"),
    path("manage/<slug:public_id>/", verify.manage, name="manage"),
    path("join/<slug:token>/", verify.join, name="join"),
    path("o/<slug:public_id>/", verify.organisation, name="organisation"),
], "verify")

verify_api_patterns = ([
    path("verify/organisations/<slug:public_id>", verify_api.organisation, name="organisation"),
], "verify_api")

# Under /operator/, with the operator's other pages.
operator_verify_patterns = [
    path("verify/", operator_verify.queue, name="verify"),
    path("verify/organisations/", operator_verify.organisations, name="verify_organisations"),
    path("verify/organisations/<slug:public_id>/", operator_verify.organisation, name="verify_organisation"),
    path("verify/<slug:public_id>/", operator_verify.case, name="verify_case"),
    path("verify/<slug:public_id>/letter/", operator_verify.letter, name="verify_letter"),
    path("verify/<slug:public_id>/person/", operator_verify.person, name="verify_person"),
    path("verify/<slug:public_id>/notes/", operator_verify.notes, name="verify_notes"),
    path("verify/<slug:public_id>/paper/<int:pk>/", operator_verify.paper, name="verify_paper"),
]
