#!/usr/bin/env python3
"""How scripts/check_doc_examples.py splits an example into what belongs at
file scope and what runs in a function. (What it says of the docs themselves
is doc-examples.yml's: it needs clang.) Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import sys
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "check_doc_examples.py"
spec = importlib.util.spec_from_file_location("check_doc_examples", SCRIPT)
check = importlib.util.module_from_spec(spec)
sys.modules["check_doc_examples"] = check
spec.loader.exec_module(check)


def chunks(*lines):
    return check.chunk_block(check.clean_lines(list(lines)))


class Chunks(unittest.TestCase):
    def test_extern_c_is_a_definition(self):
        # A plug-in's entry point: its string is blanked when the line is read.
        self.assertEqual(chunks('extern "C" MY_EXPORT void My_PluginInit(const Host* host) {',
                                '    if (!host) return;',
                                '}'), [("def", 0, 2)])
        self.assertEqual(chunks('extern "C" MY_EXPORT int My_PluginAbiVersion();'), [("def", 0, 0)])
        self.assertEqual(chunks('extern "C" {', 'int My_PluginAbiVersion();', '}'), [("def", 0, 2)])

    def test_a_macro_line_and_what_follows_it(self):
        self.assertEqual(chunks('MY_DEFINE_VERSION()     // My_PluginAbiVersion()', '',
                                'extern "C" void My_PluginInit(const Host* host) {', '}'),
                         [("def", 0, 0), ("def", 2, 3)])

    def test_statements_stay_together(self):
        self.assertEqual(chunks('auto button = CreateButton("ok");', 'button->SetText("Save");'), [("stmt", 0, 1)])


if __name__ == "__main__":
    unittest.main()
