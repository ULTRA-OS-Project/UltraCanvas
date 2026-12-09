#!/usr/bin/env python3
"""What scripts/check_menu_icons.py reports: a MenuIconPath("...") call or an
addAction(Tr("..."), "x.svg", ...) icon that names no file of
media/icons/menu/ - in a source that builds its icon paths from that folder
only - and, against the real tree, that UltraFiler's Extras submenu names an
icon for each of its entries. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import re
import sys
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "check_menu_icons.py"
spec = importlib.util.spec_from_file_location("check_menu_icons", SCRIPT)
check = importlib.util.module_from_spec(spec)
sys.modules["check_menu_icons"] = check
spec.loader.exec_module(check)

HELPER = 'std::string MenuIconPath(const char* f) { return dir + "media/icons/menu/" + f; }\n'


class NamedIcons(unittest.TestCase):
    def test_call_and_add_action(self):
        text = HELPER + (
            'menu.AddItem(MenuItemData::Submenu(Tr("New"), MenuIconPath("new.svg"), items));\n'
            'addAction(Tr("Extract"), "extract.svg", anyArchive, cb);\n')
        self.assertEqual(check.named_icons(text), [(2, "new.svg"), (3, "extract.svg")])

    def test_label_with_escaped_quote(self):
        text = HELPER + 'addAction(Tr("Say \\"hi\\""), "say.svg", true, cb);\n'
        self.assertEqual(check.named_icons(text), [(2, "say.svg")])

    def test_other_icon_folder_is_skipped(self):
        # ArtCreator / UltraPaint: a MenuIconPath of their own folder.
        text = ('std::string MenuIconPath(const char* f) { return dir + "media/ArtCreator/" + f; }\n'
                'MenuIconPath("layer-add.svg");\n')
        self.assertEqual(check.named_icons(text), [])

    def test_tree_node_icon_is_not_a_menu_icon(self):
        text = HELPER + 'MakeFolderNodeData(kNetworkNodeId, Tr("Network"), "network.svg");\n'
        self.assertEqual(check.named_icons(text), [])

    def test_variable_argument_is_not_a_name(self):
        self.assertEqual(check.named_icons(HELPER + 'item.iconPath = MenuIconPath(icon);\n'), [])


class MissingIcons(unittest.TestCase):
    def test_reports_only_the_absent(self):
        text = HELPER + 'MenuIconPath("share.svg");\nMenuIconPath("shrae.svg");\n'
        self.assertEqual(check.missing_icons(text, {"share.svg"}), [(3, "shrae.svg")])


class RealTree(unittest.TestCase):
    ROOT = SCRIPT.parent.parent

    def test_tree_is_clean(self):
        existing = {p.name for p in check.ICON_DIR.glob("*.svg")}
        for rel in ("UltraCanvas/core/UltraCanvasFilerWidget.cpp",
                    "Apps/UltraFiler/UltraFilerWindow.cpp"):
            text = (self.ROOT / rel).read_text(encoding="utf-8")
            self.assertEqual(check.missing_icons(text, existing), [], rel)

    def assert_entries_carry_icons(self, rel, labels):
        # Every entry built with one of these labels carries an icon: each
        # MenuItemData::Action / Submenu(Tr("<label>") is followed by
        # MenuIconPath - all of them, so a second menu with the same label
        # (the tree's Pin beside Extras' Pin) is held too.
        text = (self.ROOT / rel).read_text(encoding="utf-8")
        for label in labels:
            built = re.findall(r'MenuItemData::(?:Action|Submenu)\(\s*Tr\("'
                               + re.escape(label) + r'"\)\s*,\s*(\S+)', text)
            self.assertTrue(built, f"{rel}: no menu entry \"{label}\"")
            for arg in built:
                self.assertTrue(arg.startswith('MenuIconPath("'),
                                f"{rel}: menu entry \"{label}\" has no icon")

    def test_ultrafiler_extras_entries_carry_icons(self):
        # Each Extras entry - the filer's own and the ones UltraFiler adds.
        self.assert_entries_carry_icons("UltraCanvas/core/UltraCanvasFilerWidget.cpp",
                                        ["Share", "Attributes", "Copy path", "Access"])
        self.assert_entries_carry_icons("Apps/UltraFiler/UltraFilerWindow.cpp",
                                        ["Find text…", "Export", "Folder content",
                                         "Folder tree content", "Folder tree as CSV",
                                         "Open prompt", "Open location", "Set folder icon",
                                         "Remove folder icon", "Pin", "Unpin"])

    def test_ultrafiler_tree_and_add_drive_entries_carry_icons(self):
        # The folder tree's context menu and the Add drive menu.
        self.assert_entries_carry_icons("Apps/UltraFiler/UltraFilerWindow.cpp",
                                        ["Copy", "Delete", "Paste", "Pin", "Unpin", "Refresh",
                                         "Configure drive", "Refresh drives", "Eject RAM disc",
                                         "FTP / SFTP server...", "Cloud storage...",
                                         "RAM disc...", "Connection log..."])

    def test_new_document_kinds_have_their_own_icons(self):
        # NewDocumentIconPath's table names files check_menu_icons.py does
        # not read (no MenuIconPath("...") literal): each must exist, and
        # each of the seven default "New >" kinds must find one of its own
        # rather than the plain page every unknown extension gets.
        text = (self.ROOT / "UltraCanvas/core/UltraCanvasFilerWidget.cpp").read_text(encoding="utf-8")
        body = text[text.index("UltraCanvasFilerWidget::NewDocumentIconPath("):]
        body = body[:body.index("return MenuIconPath(\"file.svg\")")]
        table = dict(re.findall(r'\{"([a-z0-9]+)",\s*"([a-z0-9-]+\.svg)"\}', body))
        self.assertTrue(table)
        for icon in set(table.values()) | {"file.svg"}:
            self.assertTrue((check.ICON_DIR / icon).is_file(), icon)
        defaults = text[text.index("newDocumentTypes = {"):]
        defaults = defaults[:defaults.index("};")]
        extensions = re.findall(r'\{Tr\("[^"]+"\),\s*"([a-z0-9]+)"', defaults)
        self.assertEqual(len(extensions), 7, extensions)
        for ext in extensions:
            self.assertIn(ext, table, f"New > {ext} falls back to the plain page")
        self.assertEqual(len({table[e] for e in extensions}), 7, "two default kinds share an icon")

    def test_open_with_entries_carry_icons(self):
        self.assert_entries_carry_icons("UltraCanvas/core/UltraCanvasFilerWidget.cpp",
                                        ["Other application…", "Open with", "New"])
        text = (self.ROOT / "UltraCanvas/core/UltraCanvasFilerWidget.cpp").read_text(encoding="utf-8")
        # An application without an icon of its own gets the plain window,
        # in the system's list and in the host's alike.
        self.assertEqual(text.count('app.iconPath.empty() ? MenuIconPath("application.svg") : app.iconPath'), 2)


if __name__ == "__main__":
    unittest.main()
