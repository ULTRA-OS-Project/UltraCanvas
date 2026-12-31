#!/usr/bin/env python3
"""What scripts/check_ui_reuse.py says about scrollbars: a function that fills
a thumb itself - also in a file whose other drawing is exempt -, a layout that
reads trackSize for the room beside the content, an application's own theme
without the person's scrollbars; and nothing for a bar drawn by the painter,
for a thumbnail, or for a style that states its size. Run with

    python3 -m unittest discover -s scripts/tests -v
"""
import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parent.parent / "check_ui_reuse.py"
spec = importlib.util.spec_from_file_location("check_ui_reuse", SCRIPT)
check = importlib.util.module_from_spec(spec)
sys.modules["check_ui_reuse"] = check
spec.loader.exec_module(check)

HAND_DRAWN = """
void View::DrawScrollbar(IRenderContext* ctx) {
    ctx->SetFillPaint(style.track);
    ctx->FillRectangle(trackRect);
    const Color thumbColor = held ? style.held : style.rest;
    ctx->SetFillPaint(thumbColor);
    ctx->FillRoundedRectangle(Rect2Dd(g.thumb), 3);
}
"""
PAINTED = """
void View::DrawScrollbars(IRenderContext* ctx) {
    LayoutScrollbars();
    verticalBar.Draw(ctx, style.scrollbarStyle, *this);
    if (verticalBar.IsHeld()) DrawPosition(ctx, verticalBar.Geometry().thumb);
}
"""


class Scrollbars(unittest.TestCase):
    def kinds(self, text, name="UltraCanvas/core/View.cpp"):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / name
            path.parent.mkdir(parents=True)
            path.write_text(text, encoding="utf-8")
            return [f.kind for f in check.check_file(path)]

    def test_a_thumb_filled_by_hand(self):
        self.assertEqual(self.kinds(HAND_DRAWN), ["hand-rolled-scrollbar"])

    def test_an_exempt_file_is_not_free_to_draw_one(self):
        reason = "// ui-reuse-exempt: the view paints its own items.\n"
        self.assertEqual(self.kinds(reason + HAND_DRAWN), ["hand-rolled-scrollbar"])

    def test_a_reason_that_names_the_scrollbar(self):
        reason = "// ui-reuse-exempt: this is the scrollbar's own painter.\n"
        self.assertEqual(self.kinds(reason + HAND_DRAWN), [])

    def test_the_painter_and_who_uses_it(self):
        self.assertEqual(self.kinds(PAINTED), [])
        self.assertEqual(self.kinds(HAND_DRAWN, "UltraCanvas/core/UltraCanvasScrollbarPainter.cpp"), [])

    def test_a_thumbnail_is_not_a_thumb_of_a_bar(self):
        strip = """
void View::DrawThumbStrip(IRenderContext* ctx) {
    ctx->SetFillPaint(style.thumbBackground);
    ctx->FillRectangle(thumbRect);
    y += thumbScroll;
}
"""
        self.assertEqual(self.kinds(strip), [])

    def test_the_room_beside_the_content(self):
        self.assertEqual(self.kinds("int room = GetStyle().scrollbarStyle.trackSize;\n"), ["scrollbar-room"])
        self.assertEqual(self.kinds("if (bar->GetStyle().trackSize == 12) x();\n"), ["scrollbar-room"])
        self.assertEqual(self.kinds("int room = GetStyle().scrollbarStyle.Gutter();\n"), [])

    def test_a_style_that_states_its_size(self):
        self.assertEqual(self.kinds("handle.trackSize = 14;\n"), [])
        # the CSS grid's tracks are no scrollbar's
        self.assertEqual(self.kinds("float a = (trackSize - itemSize) * 0.5f;\n"), [])

    def test_an_own_theme(self):
        fonts = "UltraCanvasTheme theme = Mine();\ntheme.TakeHostFonts(host);\n"
        self.assertEqual(self.kinds(fonts, "Apps/Mine/main.cpp"), ["own-theme-without-shape"])
        self.assertEqual(self.kinds(fonts + "theme.TakeHostShape(host);\n", "Apps/Mine/main.cpp"), [])
        self.assertEqual(self.kinds(fonts), [])   # the framework's own FromHost

    def test_the_tree_is_clean(self):
        root = SCRIPT.parent.parent
        painter = root / "UltraCanvas" / "core" / "UltraCanvasScrollbar.cpp"
        self.assertEqual([f.kind for f in check.check_file(painter)], [])


if __name__ == "__main__":
    unittest.main()
