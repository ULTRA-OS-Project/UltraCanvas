// Tests/Fuzz/FuzzLeakSuppressions.cpp
// What LeakSanitizer takes for a leak in the readers' fuzzers
// (ReaderFuzzers.cmake) and is none.
//
// A reader measures the texts of a drawing, and so loads fonts
// (VectorStorage::TextRunMeasurer). fontconfig keeps the entries of a font
// pattern by their distance from the pattern (FcPattern::elts_offset), not by
// their address; LeakSanitizer looks for addresses, finds none, and reports
// the entries of every pattern Pango still holds. Reading one file five
// thousand times takes no more memory than reading it ten times.
//
// Only what fontconfig itself allocated is left out. A context, a layout or a
// font a reader forgets is Pango's, cairo's or the framework's memory, and is
// still reported.
// Version: 1.0.0
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework

extern "C" const char* __lsan_default_suppressions();

extern "C" const char* __lsan_default_suppressions() {
    return "leak:libfontconfig\n";
}
