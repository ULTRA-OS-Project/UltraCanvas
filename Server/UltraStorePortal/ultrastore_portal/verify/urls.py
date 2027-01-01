"""UltraVerify's addresses: its pages, its JSON service, and its part of the
operator's pages. Where they are is said in urls.py (<root>/verify/) and in
urls_verify.py (a host of its own).

Version: 0.2.0 - a person's proofs, the code to show, the calls of the application
Version: 0.1.0
"""

from django.urls import path

from ..api import verify as verify_api
from ..web import operator_verify, verify

verify_patterns = ([
    path("", verify.home, name="home"),
    path("new/", verify.new, name="new"),
    path("identity/", verify.identity, name="identity"),
    path("get/", verify.get, name="get"),
    path("proofs/<slug:kind>/delete/", verify.proof_delete, name="proof_delete"),
    path("phone/", verify.phone, name="phone"),
    path("mark/", verify.mark, name="mark"),
    path("told/", verify.told_page, name="told"),
    path("show/", verify.show_page, name="show"),
    path("check/", verify.check, name="check_page"),
    path("check/<str:code>/", verify.check, name="check"),
    path("p/<slug:public_id>/", verify.person, name="person"),
    path("case/<slug:public_id>/", verify.case, name="case"),
    path("case/<slug:public_id>/paper/<int:pk>/delete/", verify.paper_remove, name="paper_remove"),
    path("manage/<slug:public_id>/", verify.manage, name="manage"),
    path("join/<slug:token>/", verify.join, name="join"),
    path("o/<slug:public_id>/", verify.organisation, name="organisation"),
], "verify")

verify_api_patterns = ([
    path("verify/organisations/<slug:public_id>", verify_api.organisation, name="organisation"),
    path("verify/keys", verify_api.keys, name="keys"),
    path("verify/me", verify_api.me_view, name="me"),
    path("verify/proofs/<slug:kind>", verify_api.proof_view, name="proof"),
    path("verify/mark", verify_api.mark_view, name="mark"),
    path("verify/told/<int:pk>", verify_api.told_view, name="told"),
    path("verify/phone", verify_api.phone_view, name="phone"),
    path("verify/phone/code", verify_api.phone_code_view, name="phone_code"),
    path("verify/show", verify_api.show_view, name="show"),
    path("verify/cases", verify_api.cases_view, name="cases"),
    path("verify/cases/<slug:public_id>", verify_api.case_view, name="case"),
    path("verify/cases/<slug:public_id>/evidence", verify_api.evidence_view, name="evidence"),
    path("verify/cases/<slug:public_id>/<slug:action>", verify_api.case_act_view, name="case_act"),
    path("verify/organisation/<slug:public_id>", verify_api.managed_view, name="managed"),
    path("verify/organisation/<slug:public_id>/<slug:action>", verify_api.managed_act_view, name="managed_act"),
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
