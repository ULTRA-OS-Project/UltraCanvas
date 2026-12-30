// include/UltraCanvasAppExtension.h
// Features added to an application by source files the application does not
// know: another edition of it, built from the same sources plus its own
// (ULTRACANVAS_EXTRA_DIRS, Docs/UltraCanvas/UltraCanvasAppExtension.md).
//
// The application says where a feature may join in with an interface of its
// own, whose calls all do nothing by default (UltraPaintExtension,
// ArtCreatorExtension, ...), and goes through the registered ones there:
//
//   for (const auto& extension : UltraCanvasAppExtensions<UltraPaintExtension>::All())
//       extension->OnWindowBuilt(*this);
//
// A feature implements the interface in its own .cpp and registers itself:
//
//   static UltraCanvasAppExtensions<UltraPaintExtension>::Registration<BatchExport> registration;
//
// That file is compiled into the program itself, not into a static library,
// whose unreferenced objects the linker leaves out - and the registration
// with them. A build with no such file has an empty list and behaves as if
// none of this were here.
// Version: 1.0.0
// Last Modified: 2026-12-29
// Author: UltraCanvas Framework
#pragma once

#include <memory>
#include <vector>

namespace UltraCanvas {

    template <class Extension>
    class UltraCanvasAppExtensions {
    public:
        using List = std::vector<std::unique_ptr<Extension>>;

        // The registered features: a file's in the order it registers them,
        // the files' in the order they are linked.
        static const List& All() { return Registered(); }

        // One static object per feature, at namespace scope in its .cpp. The
        // feature is made before main() runs: its constructor cannot use the
        // application, a window or a translation yet.
        template <class Feature>
        struct Registration {
            Registration() { Registered().push_back(std::make_unique<Feature>()); }
        };

    private:
        static List& Registered() {
            static List list;
            return list;
        }
    };

} // namespace UltraCanvas
