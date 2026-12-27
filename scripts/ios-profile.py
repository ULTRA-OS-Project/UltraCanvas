#!/usr/bin/env python3
"""scripts/ios-profile.py - read iOS provisioning profiles (.mobileprovision),
and macOS ones (.provisionprofile) for the Mac App Store package
(package-macos.sh --mas-app).

What scripts/ios-sign-app.sh and scripts/ios-make-ipas.sh ask of a profile:
which app it is for, what kind it is, which certificates sign with it, and
the entitlements to sign with. No Apple tool is needed: a profile is a
signed (CMS) message around a property list, and the list sits in it as
plain XML, so this runs anywhere Python does.

Usage:
  ios-profile.py list <profile or folder>...
      One line per profile: kind, bundle identifier pattern, team, expiry,
      devices, name, file.
  ios-profile.py pick --bundle-id <id> [--kind <kind>] [--platform ios|macos] <profile or folder>...
      Prints the file of the best profile for that app: an exact identifier
      before a wildcard, a longer wildcard before a shorter one, expired
      ones never. Exit status 1 when there is none.
  ios-profile.py kinds --bundle-id <id> [--platform ios|macos] <profile or folder>...
      One line per kind that has a profile for that app: "<kind>\\t<file>".
  ios-profile.py field <profile> <kind|team|prefix|pattern|uuid|name|expires|certificates|platforms>
      One value; certificates is one SHA-1 per line (upper case), the form
      `security find-identity` prints; platforms the profile's Platform
      list, space-separated, as Apple writes it (iOS, OSX, xrOS, ...).
  ios-profile.py entitlements --bundle-id <id> <profile> <out.plist>
      The entitlements to sign that app with: the profile's own, with the
      wildcard in application-identifier and keychain-access-groups replaced
      by the app's identifier (a signature must name the app itself), and
      any other entitlement whose value is still a wildcard left out and
      named on stderr.

Kinds: development (installs on the profile's devices, debuggable), adhoc
(installs on the profile's devices), appstore (for App Store Connect and
TestFlight only: installs on no device directly), enterprise (in-house, any
device).

Platforms: --platform macos takes only a profile whose Platform list has
OSX; --platform ios one without it (a profile that names no platform counts
as iOS's, as the older ones do). A macOS profile names its app in
com.apple.application-identifier rather than application-identifier; both
are read.
"""
import argparse
import datetime
import hashlib
import os
import plistlib
import sys

KINDS = ("development", "adhoc", "appstore", "enterprise")
PLATFORMS = ("ios", "macos")


class ProfileError(Exception):
    pass


def read_plist(path):
    """The property list inside a .mobileprovision (or a bare .plist)."""
    with open(path, "rb") as handle:
        data = handle.read()
    start = data.find(b"<?xml")
    end = data.rfind(b"</plist>")
    if start < 0 or end < 0:
        raise ProfileError(f"{path}: no property list inside (not a provisioning profile?)")
    try:
        return plistlib.loads(data[start:end + len(b"</plist>")])
    except Exception as error:  # plistlib raises several kinds
        raise ProfileError(f"{path}: its property list does not parse ({error})") from error


class Profile:
    def __init__(self, path):
        self.path = path
        self.plist = read_plist(path)
        self.entitlements = self.plist.get("Entitlements") or {}
        # A macOS profile writes it com.apple.application-identifier.
        app_id = (self.entitlements.get("application-identifier")
                  or self.entitlements.get("com.apple.application-identifier"))
        if not app_id or "." not in app_id:
            raise ProfileError(f"{path}: no application-identifier in its entitlements")
        # <prefix>.<bundle id or pattern>; the prefix is the team's id, or an
        # older app's own seed id.
        self.prefix, self.pattern = app_id.split(".", 1)
        teams = self.plist.get("TeamIdentifier") or []
        self.team = teams[0] if teams else self.prefix
        self.name = self.plist.get("Name", "")
        self.uuid = self.plist.get("UUID", "")
        self.expires = self.plist.get("ExpirationDate")
        self.devices = self.plist.get("ProvisionedDevices")
        self.platforms = [str(p) for p in self.plist.get("Platform") or []]
        self.certificates = [hashlib.sha1(bytes(c)).hexdigest().upper()
                             for c in self.plist.get("DeveloperCertificates") or []]

    @property
    def kind(self):
        if self.plist.get("ProvisionsAllDevices"):
            return "enterprise"
        if self.devices is not None:
            return "development" if self.entitlements.get("get-task-allow") else "adhoc"
        return "appstore"

    def for_platform(self, platform):
        """Whether the profile is for `platform` (ios, macos; None: any)."""
        if platform is None:
            return True
        is_macos = "OSX" in self.platforms
        return is_macos if platform == "macos" else not is_macos

    def expired(self, now=None):
        if self.expires is None:
            return False
        now = now or datetime.datetime.now(datetime.timezone.utc)
        expires = self.expires
        if expires.tzinfo is None:  # plistlib gives naive UTC
            expires = expires.replace(tzinfo=datetime.timezone.utc)
        return expires <= now

    def match(self, bundle_id):
        """How well the profile fits: None for not at all, else a number -
        an exact identifier beats every wildcard, a longer wildcard a
        shorter one."""
        if self.pattern == bundle_id:
            return 1_000_000
        if self.pattern.endswith("*"):
            stem = self.pattern[:-1]
            if bundle_id.startswith(stem) and len(bundle_id) > len(stem):
                return len(stem)
        return None

    def entitlements_for(self, bundle_id):
        """(entitlements, names left out)."""
        app_id = f"{self.prefix}.{bundle_id}"
        result, dropped = {}, []
        for key, value in self.entitlements.items():
            if key in ("application-identifier", "com.apple.application-identifier"):
                result[key] = app_id
            elif key == "keychain-access-groups":
                result[key] = [app_id if str(group).endswith("*") else group for group in value]
            elif has_wildcard(value):
                dropped.append(key)
            else:
                result[key] = value
        return result, dropped


def has_wildcard(value):
    if isinstance(value, str):
        return "*" in value
    if isinstance(value, (list, tuple)):
        return any(has_wildcard(item) for item in value)
    return False


def collect(paths):
    """Every profile named, or in a folder named (not its subfolders)."""
    files = []
    for path in paths:
        if os.path.isdir(path):
            for name in sorted(os.listdir(path)):
                if name.lower().endswith((".mobileprovision", ".provisionprofile")):
                    files.append(os.path.join(path, name))
        else:
            files.append(path)
    profiles = []
    for path in files:
        try:
            profiles.append(Profile(path))
        except (ProfileError, OSError) as error:
            print(f"ios-profile: skipped - {error}", file=sys.stderr)
    return profiles


def best(profiles, bundle_id, kind=None, now=None, platform=None):
    chosen, chosen_score = None, None
    for profile in profiles:
        if kind and profile.kind != kind:
            continue
        if not profile.for_platform(platform):
            continue
        if profile.expired(now):
            continue
        score = profile.match(bundle_id)
        if score is None:
            continue
        if chosen_score is None or score > chosen_score:
            chosen, chosen_score = profile, score
    return chosen


def main(argv=None):
    parser = argparse.ArgumentParser(description="Read iOS and macOS provisioning profiles.")
    commands = parser.add_subparsers(dest="command", required=True)

    listing = commands.add_parser("list")
    listing.add_argument("paths", nargs="+")

    pick = commands.add_parser("pick")
    pick.add_argument("--bundle-id", required=True)
    pick.add_argument("--kind", choices=KINDS)
    pick.add_argument("--platform", choices=PLATFORMS)
    pick.add_argument("paths", nargs="+")

    kinds = commands.add_parser("kinds")
    kinds.add_argument("--bundle-id", required=True)
    kinds.add_argument("--platform", choices=PLATFORMS)
    kinds.add_argument("paths", nargs="+")

    field = commands.add_parser("field")
    field.add_argument("profile")
    field.add_argument("name", choices=("kind", "team", "prefix", "pattern", "uuid", "name",
                                        "expires", "certificates", "platforms"))

    entitlements = commands.add_parser("entitlements")
    entitlements.add_argument("--bundle-id", required=True)
    entitlements.add_argument("profile")
    entitlements.add_argument("out")

    args = parser.parse_args(argv)

    if args.command == "list":
        profiles = collect(args.paths)
        for profile in profiles:
            expires = profile.expires.strftime("%Y-%m-%d") if profile.expires else "-"
            if profile.expired():
                expires += " EXPIRED"
            devices = "-" if profile.devices is None else str(len(profile.devices))
            print(f"{profile.kind}\t{profile.pattern}\tteam {profile.team}\texpires {expires}\t"
                  f"devices {devices}\t{profile.name}\t{profile.path}")
        return 0 if profiles else 1

    if args.command == "pick":
        chosen = best(collect(args.paths), args.bundle_id, args.kind, platform=args.platform)
        if chosen is None:
            wanted = f"{args.kind} " if args.kind else ""
            wanted += f"{args.platform} " if args.platform else ""
            print(f"ios-profile: no {wanted}profile for '{args.bundle_id}' that has not expired",
                  file=sys.stderr)
            return 1
        print(chosen.path)
        return 0

    if args.command == "kinds":
        profiles = collect(args.paths)
        for kind in KINDS:
            chosen = best(profiles, args.bundle_id, kind, platform=args.platform)
            if chosen is not None:
                print(f"{kind}\t{chosen.path}")
        return 0

    try:
        profile = Profile(args.profile)
    except (ProfileError, OSError) as error:
        print(f"ios-profile: {error}", file=sys.stderr)
        return 2

    if args.command == "field":
        if args.name == "certificates":
            print("\n".join(profile.certificates))
        elif args.name == "expires":
            print(profile.expires.strftime("%Y-%m-%d") if profile.expires else "")
        elif args.name == "platforms":
            print(" ".join(profile.platforms))
        else:
            print(getattr(profile, args.name))
        return 0

    if args.command == "entitlements":
        if profile.match(args.bundle_id) is None:
            print(f"ios-profile: the profile is for '{profile.pattern}', the app is "
                  f"'{args.bundle_id}'", file=sys.stderr)
            return 1
        result, dropped = profile.entitlements_for(args.bundle_id)
        for key in dropped:
            print(f"ios-profile: left out the entitlement {key} (its value in the profile is a "
                  f"wildcard; an app that uses it signs with its own entitlements)",
                  file=sys.stderr)
        with open(args.out, "wb") as handle:
            plistlib.dump(result, handle)
        return 0

    return 2


if __name__ == "__main__":
    sys.exit(main())
