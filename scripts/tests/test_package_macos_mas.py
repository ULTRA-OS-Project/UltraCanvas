#!/usr/bin/env python3
"""package-macos.sh --mas-app: what ChatCube's Mac App Store bundle is made
of - the identifier of its App Store Connect record, the entitlements of its
App Sandbox (ad hoc, and with the profile's team), a companion's, the build
number, what is left out, and the Info.plist keys of its local network. The
functions are taken out of the script and run in bash, and what they print
is read as a property list, so no Mac is needed. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import plistlib
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SCRIPT = ROOT / "package-macos.sh"
TEAM = "29638T25M9"


def function(name):
    text = SCRIPT.read_text(encoding="utf-8")
    found = re.search(rf"^{name}\(\) \{{\n.*?^\}}\n", text, re.M | re.S)
    assert found, f"{name} is not in package-macos.sh"
    return found.group(0)


def line(pattern):
    found = re.search(pattern, SCRIPT.read_text(encoding="utf-8"), re.M)
    assert found, f"{pattern} is not in package-macos.sh"
    return found.group(0)


USAGE = ("camera_usage", "microphone_usage", "bluetooth_usage", "location_usage")


def run(call, *functions, extra=()):
    """The call's output, in bash with the script's options and its functions."""
    program = "\n".join(("set -e -o pipefail", *extra, *(function(f) for f in functions), call))
    done = subprocess.run(["bash", "-c", program], text=True, capture_output=True, timeout=60)
    return done.returncode, done.stdout, done.stderr


def entitlements(*args):
    code, out, err = run("mas_write_entitlements " + " ".join(args), "mas_write_entitlements",
                         "mas_sandbox_of", "mas_record_id", *USAGE)
    assert code == 0, err
    return plistlib.loads(out.encode())


class MacAppStoreBundle(unittest.TestCase):
    def test_the_identifier_is_the_records_exactly(self):
        # App Store Connect compares it with the record's in case too: the
        # iOS upload with eu.ultraos.ChatCube was refused on 2026-12-19.
        self.assertEqual(run("mas_record_id ChatCube", "mas_record_id")[1], "eu.ultraos.chatcube\n")
        self.assertEqual(run("mas_record_id Texter", "mas_record_id")[1], "")
        # The suite's ChatCube.app is made with it, so --mas-app does not
        # refuse its own bundle.
        self.assertRegex(SCRIPT.read_text(encoding="utf-8"),
                         r'package_if_built "ChatCube" build_app_bundle \\\s+"ChatCube" \\\s+"ChatCube" \\\s+'
                         r'"\$\(mas_record_id ChatCube\)"')

    def test_the_ad_hoc_signature_is_sandboxed_and_claims_no_team(self):
        granted = entitlements("ChatCube")
        self.assertTrue(all(value is True for value in granted.values()), granted)
        self.assertEqual(sorted(granted), sorted("com.apple.security." + key for key in (
            "app-sandbox", "network.client", "network.server", "files.user-selected.read-write", "print",
            "device.camera", "device.audio-input", "personal-information.location")))

    def test_the_stores_signature_names_the_app_and_the_team(self):
        granted = entitlements("ChatCube", TEAM, TEAM)
        self.assertEqual(granted["com.apple.application-identifier"], f"{TEAM}.eu.ultraos.chatcube")
        self.assertEqual(granted["com.apple.developer.team-identifier"], TEAM)
        self.assertIs(granted["com.apple.security.app-sandbox"], True)

    def test_an_app_with_no_devices_is_sandboxed_only(self):
        self.assertEqual(entitlements("Texter"), {"com.apple.security.app-sandbox": True})

    def test_a_companion_inherits_the_apps_sandbox(self):
        code, out, err = run("mas_write_helper_entitlements", "mas_write_helper_entitlements")
        self.assertEqual(code, 0, err)
        self.assertEqual(plistlib.loads(out.encode()), {"com.apple.security.app-sandbox": True,
                                                        "com.apple.security.inherit": True})

    def test_the_build_number(self):
        def version(*args):
            code, out, _ = run("mas_bundle_version " + " ".join(f"'{a}'" for a in args), "mas_bundle_version")
            return out.strip() if code == 0 else None
        self.assertEqual(version("0.1.76"), "0.1.76")
        self.assertEqual(version("0.1.76", ""), "0.1.76")
        self.assertEqual(version("0.1.76", "4512.1"), "4512.1")
        self.assertEqual(version("0.1.76", "7"), "7")
        self.assertIsNone(version("0.1.76", "4512.1.2.3"))
        self.assertIsNone(version("0.1.76", "4512-1"))
        self.assertIsNone(version("0.1.76", "1.2a"))

    def test_signal_is_left_out(self):
        # Its module starts signal-cli, outside the bundle and the sandbox.
        self.assertEqual(run("mas_left_out_of ChatCube", "mas_left_out_of")[1].split(),
                         ["PlugIns/UltraIM/ultraim_signal.*"])
        self.assertEqual(run("mas_left_out_of Texter", "mas_left_out_of")[1], "")


# PlistBuddy and plutil as mas_prepare_bundle calls them, for bash on any
# system: each PlistBuddy call is noted, one a line, in $CALLS; the bundle is
# eu.ultraos.chatcube; a key to delete is not there (PlistBuddy fails then).
FAKE_PLIST_TOOLS = (
    'function /usr/libexec/PlistBuddy { echo "$*" >> "$CALLS"; case "$*" in '
    '*"Print :CFBundleIdentifier"*) echo eu.ultraos.chatcube ;; *Delete*) return 1 ;; esac; }',
    "plutil() { :; }",
    "app_own_version() { echo 0.1.87; }",
)


class ExportCompliance(unittest.TestCase):
    def prepare(self, answer=None):
        """The PlistBuddy calls of mas_prepare_bundle on a ChatCube.app, and its output."""
        with tempfile.TemporaryDirectory() as folder:
            app = Path(folder) / "ChatCube.app"
            (app / "Contents").mkdir(parents=True)
            calls = Path(folder) / "calls"
            calls.write_text("", encoding="utf-8")
            call = f'mas_prepare_bundle "{app}"'
            if answer is not None:
                call = f'mas_export_compliance_of() {{ echo "{answer}"; }}\n{call}'
            code, out, err = run(call, "mas_prepare_bundle", "mas_record_id", "mas_left_out_of",
                                 "mas_bundle_version", "mas_export_compliance_of",
                                 extra=(f'CALLS="{calls}"', "MAS_BUILD_NUMBER=7111.1", *FAKE_PLIST_TOOLS))
            self.assertEqual(code, 0, err)
            plist = str(app / "Contents" / "Info.plist")
            return [line.replace(plist, "Info.plist") for line in calls.read_text().splitlines()], out

    def test_chatcube_says_it_carries_encryption_of_its_own(self):
        # Its maker's declaration (Apps/ChatCube/macos/README.md): standard
        # algorithms besides Apple's - TLS, libsodium, Olm and Megolm, MTProto.
        self.assertEqual(run("mas_export_compliance_of ChatCube", "mas_export_compliance_of")[1], "true\n")

    def test_every_store_app_answers(self):
        # --mas-app refuses an app without an answer; this keeps the two
        # lists together.
        apps = re.findall(r"^\s+(\w+)\) echo", function("mas_record_id"), re.M)
        self.assertIn("ChatCube", apps)
        for app in apps:
            answer = run(f"mas_export_compliance_of {app}", "mas_export_compliance_of")[1].split()
            self.assertIn(answer[:1], (["true"], ["false"]), app)

    def test_the_bundle_answers_the_export_questions(self):
        calls, out = self.prepare()
        self.assertIn("-c Add :ITSAppUsesNonExemptEncryption bool true Info.plist", calls)
        self.assertFalse(any("Add :ITSEncryptionExportComplianceCode" in call for call in calls), calls)
        self.assertIn("-c Set :CFBundleShortVersionString 0.1.87 -c Set :CFBundleVersion 7111.1 Info.plist", calls)
        self.assertIn("ITSAppUsesNonExemptEncryption true", out)

    def test_the_compliance_code_goes_in_once_apple_has_given_it(self):
        calls, out = self.prepare("true A1B2C3D4")
        self.assertIn("-c Add :ITSAppUsesNonExemptEncryption bool true Info.plist", calls)
        self.assertIn("-c Add :ITSEncryptionExportComplianceCode string A1B2C3D4 Info.plist", calls)
        self.assertIn("export compliance code A1B2C3D4", out)

    def test_an_app_without_encryption_of_its_own_says_so(self):
        calls, _ = self.prepare("false")
        self.assertIn("-c Add :ITSAppUsesNonExemptEncryption bool false Info.plist", calls)


class LocalNetworkKeys(unittest.TestCase):
    def keys(self, app, display):
        code, out, err = run(f"privacy_plist_entries {app} {display}", "privacy_plist_entries", "xml_escape",
                             "local_network_usage", "app_bonjour_services", *USAGE,
                             extra=(line(r"^BONJOUR_SERVICES=\(.*\)$"),))
        self.assertEqual(code, 0, err)
        return plistlib.loads(f"<plist version=\"1.0\"><dict>{out}</dict></plist>".encode())

    def test_chatcube_announces_its_own_service(self):
        keys = self.keys("ChatCube", "ChatCube")
        self.assertIn("_chatcube._tcp", keys["NSBonjourServices"])
        self.assertIn("_ipp._tcp", keys["NSBonjourServices"])
        self.assertIn("ChatCube", keys["NSLocalNetworkUsageDescription"])
        for key in ("NSCameraUsageDescription", "NSMicrophoneUsageDescription",
                    "NSLocationWhenInUseUsageDescription"):
            self.assertTrue(keys[key], key)

    def test_another_app_has_the_frameworks_services_only(self):
        keys = self.keys("Texter", "Texter")
        self.assertNotIn("_chatcube._tcp", keys["NSBonjourServices"])
        self.assertIn("printers and scanners", keys["NSLocalNetworkUsageDescription"])

    def test_the_service_type_is_the_one_chatcube_direct_registers(self):
        source = (ROOT / "UltraCanvas/Plugins/UltraIM/direct/DirectLan.cpp").read_text(encoding="utf-8")
        registered = re.search(r'kServiceType = "([^"]+)"', source).group(1)
        self.assertEqual(run("app_bonjour_services ChatCube", "app_bonjour_services")[1].split(), [registered])


if __name__ == "__main__":
    unittest.main()
