#!/usr/bin/env python3
"""What scripts/generate_showcase_catalogue.py reads from the DemoApp's
registrations - names, descriptions in several literals, variants, commented
out pages, #ifdef / #else twins, the browser build's #ifndef __EMSCRIPTEN__ -
and, against the real tree, that Docs/UltraCanvasShowcaseCatalogue.md is
current. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import sys
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "generate_showcase_catalogue.py"
spec = importlib.util.spec_from_file_location("generate_showcase_catalogue", SCRIPT)
gen = importlib.util.module_from_spec(spec)
sys.modules["generate_showcase_catalogue"] = gen
spec.loader.exec_module(gen)


def page(var, name, description, variants=()):
    text = (f'        {var}.AddItem("{name.lower()}", Tr("{name}"), Tr("{description}"),\n'
            '                      ImplementationStatus::FullyImplemented,\n'
            '                      [this]() { return Create(); })')
    for v in variants:
        text += f'\n                .AddVariant("{name.lower()}", Tr("{v}"))'
    return text + ";\n"


class Parse(unittest.TestCase):
    def test_name_description_variants(self):
        src = ("auto chartBuilder = DemoCategoryBuilder(this, DemoCategory::Charts);\n"
               + page("chartBuilder", "Bar Chart", "Bars", ["Stacked", "Grouped"]))
        self.assertEqual(gen.parse(src)["chartBuilder"],
                         [("Bar Chart", "Bars", ["Stacked", "Grouped"], False)])

    def test_variant_equal_to_name_is_left_out(self):
        src = page("chartBuilder", "Candlestick Chart", "OHLC", ["Candlestick Chart", "Heikin-Ashi"])
        self.assertEqual(gen.parse(src)["chartBuilder"][0][2], ["Heikin-Ashi"])

    def test_name_on_its_own_line_and_joined_description(self):
        src = ('basicBuilder.AddItem("checkbox",\n'
               '                     Tr("Checkbox / Radio / Switch"),\n'
               '                     Tr("Interactive checkbox controls "\n'
               '                        "with multiple states"),\n'
               '                     ImplementationStatus::FullyImplemented, nullptr);\n')
        self.assertEqual(gen.parse(src)["basicBuilder"],
                         [("Checkbox / Radio / Switch",
                           "Interactive checkbox controls with multiple states", [], False)])

    def test_escaped_quote_and_entity(self):
        src = ('basicBuilder.AddItem("t", Tr("Text Input"), Tr("Fields"), s, f)\n'
               '    .AddVariant("t", Tr("Clear / \\"Reset\\" Button"))\n'
               '    .AddVariant("t", Tr("Progress &amp; Linear"));\n')
        self.assertEqual(gen.parse(src)["basicBuilder"][0][2],
                         ['Clear / "Reset" Button', "Progress & Linear"])

    def test_commented_out_pages_are_left_out(self):
        src = ("//        diagramBuilder.AddItem(\"plantuml\", \"PlantUML\", \"UML\",\n"
               "//                ImplementationStatus::NotImplemented, nullptr);\n"
               "/* diagramBuilder.AddItem(\"mermaid\", \"Mermaid\", \"Mermaid\", s, f); */\n"
               + page("diagramBuilder", "Venn Diagram", "Sets"))
        self.assertEqual([p[0] for p in gen.parse(src)["diagramBuilder"]], ["Venn Diagram"])

    def test_ifdef_else_twins_are_listed_once(self):
        src = ("#ifdef ULTRACANVAS_HAS_OCR_PLUGIN\n"
               + page("toolsBuilder", "OCR", "Optical Character Recognition", ["Scan"])
               + "#else\n"
               + page("toolsBuilder", "OCR", "Plugin not built")
               + "#endif\n")
        self.assertEqual(gen.parse(src)["toolsBuilder"],
                         [("OCR", "Optical Character Recognition", ["Scan"], False)])

    def test_browser_build_leaves_out_ifndef_emscripten(self):
        src = ("#ifndef __EMSCRIPTEN__\n"
               + page("chartBuilder", "Waveform Chart", "Audio")
               + "#else\n"
               + page("chartBuilder", "Browser Chart", "Only in the browser")
               + "#endif\n"
               + "#ifdef HAS_LIBVIPS\n"
               + page("chartBuilder", "Heat map", "Cells")
               + "#endif\n")
        self.assertEqual([(p[0], p[3]) for p in gen.parse(src)["chartBuilder"]],
                         [("Waveform Chart", True), ("Browser Chart", False), ("Heat map", False)])

    def test_left_out_builder_is_not_read(self):
        src = (page("dependenciesBuilder", "Dependencies", "Libraries")
               + page("widgetsBuilder", "Album", "Photos"))
        pages = gen.parse(src)
        self.assertNotIn("dependenciesBuilder", pages)
        self.assertEqual([p[0] for p in pages["widgetsBuilder"]], ["Album"])


class Categories(unittest.TestCase):
    def test_a_new_category_must_be_placed(self):
        src = ("auto chartBuilder = DemoCategoryBuilder(this, DemoCategory::Charts);\n"
               "auto dependenciesBuilder = DemoCategoryBuilder(this, DemoCategory::Dependencies);\n"
               "auto gamesBuilder = DemoCategoryBuilder(this, DemoCategory::Games);\n"
               "// auto oldBuilder = DemoCategoryBuilder(this, DemoCategory::Old);\n")
        self.assertEqual(gen.unplaced_categories(src), ["gamesBuilder"])

    def test_every_category_of_the_real_tree_is_placed(self):
        self.assertEqual(gen.unplaced_categories(gen.SOURCE.read_text(encoding="utf-8")), [])

    def test_formats_and_modules_are_read(self):
        src = (page("bitmapBuilder", "PNG Images", "PNG display")
               + page("modulesBuilder", "Ultra Crypt", "Hashing"))
        pages = gen.parse(src)
        self.assertEqual([p[0] for p in pages["bitmapBuilder"]], ["PNG Images"])
        self.assertEqual([p[0] for p in pages["modulesBuilder"]], ["Ultra Crypt"])


class Render(unittest.TestCase):
    def test_counts_and_chart_engine_pages(self):
        pages = {var: [] for var, _, _ in gen.CATEGORIES}
        pages["chartBuilder"] = [("Chart Engine", "", [], False),
                                 ("Chart Engine Comparison", "", [], False),
                                 ("Bar Chart", "Bars", [], False)]
        pages["diagramBuilder"] = [("Venn Diagram", "Sets", [], False)]
        pages["infoBuilder"] = [("SWOT Diagram", "Four panels", [], False)]
        text = gen.render(pages)
        self.assertIn("| Charts | 3 (1 chart types and the 2 chart-engine pages) |", text)
        self.assertIn("| **Total** | **5** |", text)
        self.assertIn("Diagrams and infographics together are 2 diagram types.", text)

    def test_entry(self):
        self.assertEqual(gen.entry(1, ("Jitter chart", "Jitter chart", [], False)), "1. **Jitter chart**")
        self.assertEqual(gen.entry(2, ("Waveform Chart", "Audio.", ["RMS"], True)),
                         "2. **Waveform Chart**: Audio (not in the browser build). Variants: RMS.")


class RealTree(unittest.TestCase):
    def test_document_is_current(self):
        self.assertEqual(gen.main(["--check"]), 0,
                         "run python3 scripts/generate_showcase_catalogue.py")


if __name__ == "__main__":
    unittest.main()
