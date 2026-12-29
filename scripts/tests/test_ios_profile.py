#!/usr/bin/env python3
"""What scripts/ios-profile.py reads out of a provisioning profile: its kind
(development, ad hoc, App Store, enterprise), which app it fits and how well
(an exact identifier before a wildcard, expired never), its certificates'
fingerprints, and the entitlements an app is signed with - the wildcard
replaced by the app's own identifier. The profiles are made here: a property
list between bytes that stand for the CMS envelope. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import contextlib
import datetime
import hashlib
import importlib.util
import io
import plistlib
import sys
import tempfile
import unittest
from pathlib import Path

TESTS = Path(__file__).resolve().parent


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


ios_profile = load("ios_profile", TESTS.parent / "ios-profile.py")

TEAM = "ABCDE12345"
CERT_A = b"certificate-a"
CERT_B = b"certificate-b"


def make_profile(folder, file_name, pattern, *, devices=None, debuggable=False,
                 all_devices=False, expires_in_days=200, certificates=(CERT_A,),
                 extra_entitlements=None, name=None, platforms=None):
    # A macOS profile (Platform OSX) names the app in
    # com.apple.application-identifier, as Apple writes it.
    macos = platforms is not None and "OSX" in platforms
    entitlements = {
        ("com.apple.application-identifier" if macos else "application-identifier"):
            f"{TEAM}.{pattern}",
        "com.apple.developer.team-identifier": TEAM,
        "get-task-allow": debuggable,
        "keychain-access-groups": [f"{TEAM}.*"],
    }
    entitlements.update(extra_entitlements or {})
    plist = {
        "Name": name or file_name,
        "UUID": "00000000-0000-0000-0000-000000000000",
        "TeamIdentifier": [TEAM],
        "ApplicationIdentifierPrefix": [TEAM],
        # Naive UTC, as plistlib reads a profile's date.
        "ExpirationDate": datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None)
                          + datetime.timedelta(days=expires_in_days),
        "DeveloperCertificates": list(certificates),
        "Entitlements": entitlements,
    }
    if devices is not None:
        plist["ProvisionedDevices"] = list(devices)
    if platforms is not None:
        plist["Platform"] = list(platforms)
    if all_devices:
        plist["ProvisionsAllDevices"] = True
    path = Path(folder) / file_name
    # A real profile is DER around the list; any bytes do for the reader.
    path.write_bytes(b"\x30\x82\x1f\x00junk" + plistlib.dumps(plist) + b"\x00trailer\xff")
    return str(path)


def run(*argv):
    out, err = io.StringIO(), io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        status = ios_profile.main(list(argv))
    return status, out.getvalue(), err.getvalue()


class IosProfileTest(unittest.TestCase):
    def setUp(self):
        self._folder = tempfile.TemporaryDirectory()
        self.folder = self._folder.name

    def tearDown(self):
        self._folder.cleanup()

    def test_kinds(self):
        dev = make_profile(self.folder, "dev.mobileprovision", "*", devices=["d1"], debuggable=True)
        adhoc = make_profile(self.folder, "adhoc.mobileprovision", "*", devices=["d1", "d2"])
        store = make_profile(self.folder, "store.mobileprovision", "com.example.App")
        house = make_profile(self.folder, "house.mobileprovision", "*", all_devices=True)
        self.assertEqual(ios_profile.Profile(dev).kind, "development")
        self.assertEqual(ios_profile.Profile(adhoc).kind, "adhoc")
        self.assertEqual(ios_profile.Profile(store).kind, "appstore")
        self.assertEqual(ios_profile.Profile(house).kind, "enterprise")

    def test_match_prefers_the_exact_identifier_then_the_longer_wildcard(self):
        make_profile(self.folder, "a-any.mobileprovision", "*", devices=["d"], debuggable=True)
        make_profile(self.folder, "b-family.mobileprovision", "com.example.*", devices=["d"],
                     debuggable=True)
        exact = make_profile(self.folder, "c-exact.mobileprovision", "com.example.Demo",
                             devices=["d"], debuggable=True)
        status, out, _ = run("pick", "--bundle-id", "com.example.Demo", self.folder)
        self.assertEqual(status, 0)
        self.assertEqual(out.strip(), exact)
        status, out, _ = run("pick", "--bundle-id", "com.example.Other", self.folder)
        self.assertTrue(out.strip().endswith("b-family.mobileprovision"))
        status, out, _ = run("pick", "--bundle-id", "org.elsewhere.App", self.folder)
        self.assertTrue(out.strip().endswith("a-any.mobileprovision"))

    def test_a_wildcard_does_not_match_its_own_stem_or_a_look_alike(self):
        path = make_profile(self.folder, "w.mobileprovision", "com.example.*", devices=["d"])
        profile = ios_profile.Profile(path)
        self.assertIsNone(profile.match("com.example."))
        self.assertIsNone(profile.match("com.examples.App"))
        self.assertIsNone(profile.match("com.example"))
        self.assertIsNotNone(profile.match("com.example.App"))

    def test_an_expired_profile_is_never_picked(self):
        make_profile(self.folder, "old.mobileprovision", "com.example.Demo", expires_in_days=-1)
        status, out, err = run("pick", "--bundle-id", "com.example.Demo", self.folder)
        self.assertEqual(status, 1)
        self.assertEqual(out, "")
        self.assertIn("no profile", err)

    def test_pick_by_kind_and_the_kinds_listing(self):
        dev = make_profile(self.folder, "dev.mobileprovision", "com.example.*", devices=["d"],
                           debuggable=True)
        store = make_profile(self.folder, "store.mobileprovision", "com.example.Demo")
        status, out, _ = run("pick", "--bundle-id", "com.example.Demo", "--kind", "appstore",
                             self.folder)
        self.assertEqual(out.strip(), store)
        status, out, _ = run("kinds", "--bundle-id", "com.example.Demo", self.folder)
        self.assertEqual(status, 0)
        self.assertEqual(out.splitlines(), [f"development\t{dev}", f"appstore\t{store}"])
        status, out, _ = run("kinds", "--bundle-id", "org.other.App", self.folder)
        self.assertEqual((status, out), (0, ""))

    def test_fields(self):
        path = make_profile(self.folder, "p.mobileprovision", "com.example.*", devices=["d"],
                            certificates=(CERT_A, CERT_B), name="Team wildcard")
        self.assertEqual(run("field", path, "team")[1].strip(), TEAM)
        self.assertEqual(run("field", path, "pattern")[1].strip(), "com.example.*")
        self.assertEqual(run("field", path, "kind")[1].strip(), "adhoc")
        self.assertEqual(run("field", path, "name")[1].strip(), "Team wildcard")
        self.assertEqual(run("field", path, "certificates")[1].split(),
                         [hashlib.sha1(CERT_A).hexdigest().upper(),
                          hashlib.sha1(CERT_B).hexdigest().upper()])

    def test_entitlements_name_the_app_itself(self):
        path = make_profile(self.folder, "p.mobileprovision", "com.example.*", devices=["d"],
                            debuggable=True,
                            extra_entitlements={
                                "aps-environment": "development",
                                "com.apple.developer.ubiquity-kvstore-identifier": f"{TEAM}.*",
                                "com.apple.developer.associated-domains": "*"})
        out_path = str(Path(self.folder) / "entitlements.plist")
        status, _, err = run("entitlements", "--bundle-id", "com.example.Demo", path, out_path)
        self.assertEqual(status, 0)
        with open(out_path, "rb") as handle:
            signed = plistlib.load(handle)
        self.assertEqual(signed["application-identifier"], f"{TEAM}.com.example.Demo")
        self.assertEqual(signed["keychain-access-groups"], [f"{TEAM}.com.example.Demo"])
        self.assertEqual(signed["com.apple.developer.team-identifier"], TEAM)
        self.assertIs(signed["get-task-allow"], True)
        self.assertEqual(signed["aps-environment"], "development")
        # A value still a wildcard cannot be signed as it stands: left out, and said.
        self.assertNotIn("com.apple.developer.ubiquity-kvstore-identifier", signed)
        self.assertNotIn("com.apple.developer.associated-domains", signed)
        self.assertIn("ubiquity-kvstore-identifier", err)
        self.assertIn("associated-domains", err)

    def test_entitlements_refuse_another_apps_profile(self):
        path = make_profile(self.folder, "p.mobileprovision", "com.example.Demo")
        out_path = str(Path(self.folder) / "entitlements.plist")
        status, _, err = run("entitlements", "--bundle-id", "com.example.Other", path, out_path)
        self.assertEqual(status, 1)
        self.assertIn("the profile is for 'com.example.Demo'", err)
        self.assertFalse(Path(out_path).exists())

    def test_a_macos_profile_is_read_and_kept_apart_from_the_ios_ones(self):
        # The Mac App Store profile of package-macos.sh --mas-app: the app in
        # com.apple.application-identifier, Platform OSX, no devices.
        mac = make_profile(self.folder, "mac.provisionprofile", "eu.example.chatcube",
                           platforms=["OSX"])
        ios = make_profile(self.folder, "ios.mobileprovision", "eu.example.*", platforms=["iOS"])
        profile = ios_profile.Profile(mac)
        self.assertEqual((profile.kind, profile.prefix, profile.pattern, profile.team),
                         ("appstore", TEAM, "eu.example.chatcube", TEAM))
        self.assertEqual(run("field", mac, "platforms")[1].strip(), "OSX")
        self.assertEqual(run("field", ios, "platforms")[1].strip(), "iOS")
        # The exact macOS profile would beat the iOS wildcard; --platform
        # keeps each to its own.
        self.assertEqual(run("pick", "--bundle-id", "eu.example.chatcube", "--kind", "appstore",
                             "--platform", "macos", self.folder)[1].strip(), mac)
        self.assertEqual(run("pick", "--bundle-id", "eu.example.chatcube", "--kind", "appstore",
                             "--platform", "ios", self.folder)[1].strip(), ios)
        status, out, err = run("pick", "--bundle-id", "eu.example.other", "--platform", "macos",
                               self.folder)
        self.assertEqual((status, out), (1, ""))
        self.assertIn("no macos profile", err)
        status, out, _ = run("kinds", "--bundle-id", "eu.example.chatcube", "--platform", "macos",
                             self.folder)
        self.assertEqual(out.splitlines(), [f"appstore\t{mac}"])
        # A profile that names no platform is an iOS one, as the older ones are.
        bare = make_profile(self.folder, "bare.mobileprovision", "org.example.App")
        self.assertTrue(ios_profile.Profile(bare).for_platform("ios"))
        self.assertFalse(ios_profile.Profile(bare).for_platform("macos"))

    def test_a_macos_profiles_entitlements_name_the_app(self):
        mac = make_profile(self.folder, "mac.provisionprofile", "eu.example.*", platforms=["OSX"])
        out_path = str(Path(self.folder) / "entitlements.plist")
        status, _, _ = run("entitlements", "--bundle-id", "eu.example.chatcube", mac, out_path)
        self.assertEqual(status, 0)
        with open(out_path, "rb") as handle:
            result = plistlib.load(handle)
        self.assertEqual(result["com.apple.application-identifier"], f"{TEAM}.eu.example.chatcube")

    def test_a_file_that_is_no_profile_is_skipped_not_fatal(self):
        (Path(self.folder) / "notes.mobileprovision").write_bytes(b"not a profile at all")
        good = make_profile(self.folder, "z.mobileprovision", "*", devices=["d"])
        status, out, err = run("list", self.folder)
        self.assertEqual(status, 0)
        self.assertIn(good, out)
        self.assertIn("skipped", err)
        self.assertEqual(run("field", str(Path(self.folder) / "notes.mobileprovision"), "kind")[0], 2)


if __name__ == "__main__":
    unittest.main()
