// OS/Linux/UltraCanvasNativeDialogsLinux.cpp
// Linux implementation of native OS dialogs using GTK+
// Uses unified DialogType, DialogButtons, DialogResult from UltraCanvasModalDialog.h
// Version: 2.5.0 - a signal that asks the program to quit closes the open dialog (RunGtkDialog)
// Version: 2.4.0 - the dialogs take the application's look, light or dark: a GTK theme that has it is
//                  chosen (the desktop's, its -dark sibling, or the built-in Adwaita) and its dark half asked for
// Version: 2.3.0 - builds without X11 (the Wayland backend): no dialog parenting there
// Version: 2.2.0
// Last Modified: 2026-12-15
// Author: UltraCanvas Framework

#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasPathUtf8.h"
#include "IODeviceManager/UltraCanvasIODevicePrintDialog.h"

#ifdef __linux__

#include <gtk-3.0/gtk/gtk.h>
#include <gtk/gtkunixprint.h>
#ifndef ULTRACANVAS_DISPLAY_WAYLAND
#include <gdk/gdkx.h>   // gdk_x11_window_foreign_new_for_display — parent dialogs to X11 windows
#endif
#include <algorithm>
#include <iostream>
#include <cstring>
#include <filesystem>
#include <vector>

namespace UltraCanvas {

    namespace {

// ===== GTK INITIALIZATION HELPER =====
        class GtkInitializer {
        public:
            static GtkInitializer& GetInstance() {
                static GtkInitializer instance;
                return instance;
            }

            bool IsInitialized() const { return initialized; }

            void EnsureInitialized() {
                if (!initialized) {
                    int argc = 0;
                    char** argv = nullptr;
                    // gtk_init_check() reports failure (e.g. no DISPLAY) instead of
                    // aborting the whole process like gtk_init() would.
                    if (gtk_init_check(&argc, &argv)) {
                        initialized = true;
                    }
                }
            }

        private:
            GtkInitializer() : initialized(false) {}
            bool initialized;
        };

        // ----- the dialogs in the application's look -----
        // Whether a GTK 3 theme of that name is installed with that style
        // sheet ("gtk.css", or "gtk-dark.css" for its dark half): looked for
        // where GTK looks - the user's themes, then the system's - in the
        // theme's gtk-3.0 folder or a gtk-3.NN one.
        bool GtkThemeHas(const std::string& theme, const char* sheet) {
            if (theme.empty()) return false;
            std::vector<std::filesystem::path> roots;
            if (const gchar* data = g_get_user_data_dir()) roots.push_back(PathFromUtf8(data) / "themes");
            if (const gchar* home = g_get_home_dir()) roots.push_back(PathFromUtf8(home) / ".themes");
            for (const gchar* const* dir = g_get_system_data_dirs(); dir && *dir; ++dir)
                roots.push_back(PathFromUtf8(*dir) / "themes");
            std::error_code ec;
            for (const auto& root : roots) {
                const std::filesystem::path folder = root / PathFromUtf8(theme);
                if (!std::filesystem::is_directory(folder, ec)) continue;
                for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
                    if (PathToUtf8(entry.path().filename()).rfind("gtk-3.", 0) != 0) continue;
                    if (std::filesystem::exists(entry.path() / sheet, ec)) return true;
                }
            }
            return false;
        }

        bool EndsWithDark(const std::string& name) {
            return name.size() > 5 && (name.compare(name.size() - 5, 5, "-dark") == 0 ||
                                       name.compare(name.size() - 5, 5, "-Dark") == 0);
        }

        // GTK draws its dialogs light or dark by the desktop's setting, so a
        // program that chose its own look - a dark ArtCreator on a light
        // desktop - opened a white Save window. Before every dialog (the look
        // can change while the program runs) GTK is asked for the look the
        // application has now. Asking for the dark half
        // (gtk-application-prefer-dark-theme) is not enough: a theme without
        // one - Yaru, whose dark side is the separate theme Yaru-dark, or a
        // theme named in the settings but not installed - is loaded light and
        // the request dropped without a word. So the theme is chosen as well:
        // the desktop's own where it has the look wanted, its "-dark" sibling
        // (or the one without the suffix, for light) where that is installed,
        // and GTK's built-in Adwaita, which has both, otherwise.
        void MatchGtkToLook() {
            GtkSettings* settings = gtk_settings_get_default();
            if (!settings) return;
            static std::string desktopTheme;          // what the desktop asked for, read once
            static bool known = false;
            if (!known) {
                known = true;
                gchar* name = nullptr;
                g_object_get(settings, "gtk-theme-name", &name, nullptr);
                if (name) { desktopTheme = name; g_free(name); }
            }
            const bool dark = UltraCanvasTheme::Current().dark;
            std::string theme = desktopTheme;
            if (dark) {
                if (EndsWithDark(desktopTheme) && GtkThemeHas(desktopTheme, "gtk.css")) theme = desktopTheme;
                else if (GtkThemeHas(desktopTheme, "gtk-dark.css")) theme = desktopTheme;
                else if (GtkThemeHas(desktopTheme + "-dark", "gtk.css")) theme = desktopTheme + "-dark";
                else theme = "Adwaita";
            } else if (EndsWithDark(desktopTheme)) {
                const std::string light = desktopTheme.substr(0, desktopTheme.size() - 5);
                theme = GtkThemeHas(light, "gtk.css") ? light : "Adwaita";
            }
            gchar* current = nullptr;
            g_object_get(settings, "gtk-theme-name", &current, nullptr);
            if (!theme.empty() && (!current || theme != current))
                g_object_set(settings, "gtk-theme-name", theme.c_str(), nullptr);
            g_free(current);
            g_object_set(settings, "gtk-application-prefer-dark-theme", dark ? TRUE : FALSE, nullptr);
        }

        // Returns true only if GTK is usable; callers should bail out gracefully
        // (empty/Cancel result) when this returns false.
        bool EnsureGtkInitialized() {
            GtkInitializer::GetInstance().EnsureInitialized();
            if (!GtkInitializer::GetInstance().IsInitialized()) return false;
            MatchGtkToLook();
            return true;
        }

        // Make a freshly-created GTK dialog transient-for (and modal to) its
        // UltraCanvas parent. UltraCanvas windows are raw X11 windows, not
        // GtkWindows, so gtk_window_set_transient_for() can't be used directly:
        // we wrap the parent's XID in a foreign GdkWindow and set the transient
        // hint at the GDK level. With no usable parent we fall back to the old
        // keep-above behaviour so the dialog still surfaces above the app.
        void ParentDialogToWindow(GtkWidget* dialog, UltraCanvasWindowBase* parent) {
            if (!dialog) return;
#ifdef ULTRACANVAS_DISPLAY_WAYLAND
            // GTK runs on its own Wayland connection and cannot be made
            // transient for a surface of another connection without
            // xdg-foreign; the dialog stays above instead.
            (void)parent;
            NativeWindowHandle xid = 0;
#else
            NativeWindowHandle xid = parent ? parent->GetNativeHandle() : 0;
#endif
            if (xid) {
#ifndef ULTRACANVAS_DISPLAY_WAYLAND
                gtk_widget_realize(dialog);
                GdkWindow* dlgGdk = gtk_widget_get_window(dialog);
                if (dlgGdk) {
                    GdkDisplay* disp = gdk_window_get_display(dlgGdk);
                    GdkWindow* parentGdk = gdk_x11_window_foreign_new_for_display(disp, xid);
                    if (parentGdk) {
                        gdk_window_set_transient_for(dlgGdk, parentGdk);
                        g_object_unref(parentGdk);
                    }
                }
#endif
                gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
            } else {
                gtk_window_set_keep_above(GTK_WINDOW(dialog), TRUE);
            }
        }

        // gtk_dialog_run holds the main thread, so a signal that asks the
        // program to quit would wait for the person to close the dialog: the
        // dialog looks for one and answers as if it had been closed.
        gint RunGtkDialog(GtkWidget* dialog) {
            const guint watch = g_timeout_add(200, [](gpointer shown) -> gboolean {
                if (UltraCanvasApplicationBase::IsExitSignalled())
                    gtk_dialog_response(GTK_DIALOG(shown), GTK_RESPONSE_DELETE_EVENT);
                return G_SOURCE_CONTINUE;
            }, dialog);
            const gint response = gtk_dialog_run(GTK_DIALOG(dialog));
            g_source_remove(watch);
            return response;
        }

// Process pending GTK events
        void ProcessGtkEvents() {
            while (gtk_events_pending()) {
                gtk_main_iteration();
            }
        }

        // A GTK dialog runs its own nested main loop on GTK's own X11
        // connection; the UltraCanvas connection is not read while it is up,
        // so clicks and keystrokes aimed at the blocked application windows
        // pile up in the UltraCanvas event queue. Dispatching them after the
        // dialog closes replays stale input — every extra click on an
        // "Open…" button would immediately reopen the just-closed dialog —
        // so pointer/keyboard events queued during the dialog are dropped.
        void DiscardQueuedUserInput() {
#ifdef ULTRACANVAS_DISPLAY_WAYLAND
            // The compositor sends a Wayland client no input while a GTK
            // dialog (its own connection, its own surface) has the focus.
            return;
#else
            auto* app = UltraCanvasApplication::GetInstance();
            Display* display = app ? app->GetDisplay() : nullptr;
            if (!display) return;
            XSync(display, False);
            XEvent dropped;
            while (XCheckMaskEvent(display,
                                   ButtonPressMask | ButtonReleaseMask |
                                   KeyPressMask | KeyReleaseMask,
                                   &dropped)) {}
#endif
        }

        // Post-dialog cleanup shared by every modal dialog in this file.
        void FinishNativeDialog() {
            ProcessGtkEvents();
            DiscardQueuedUserInput();
        }

// Convert DialogType to GTK message type
        GtkMessageType ToGtkMessageType(DialogType type) {
            switch (type) {
                case DialogType::Information: return GTK_MESSAGE_INFO;
                case DialogType::Successful:     return GTK_MESSAGE_INFO;
                case DialogType::Warning:     return GTK_MESSAGE_WARNING;
                case DialogType::Error:       return GTK_MESSAGE_ERROR;
                case DialogType::Question:    return GTK_MESSAGE_QUESTION;
                case DialogType::Custom:
                default:                      return GTK_MESSAGE_INFO;
            }
        }

// Convert DialogButtons to GTK buttons type
        GtkButtonsType ToGtkButtonsType(DialogButtons buttons) {
            switch (buttons) {
                case DialogButtons::OK:              return GTK_BUTTONS_OK;
                case DialogButtons::OKCancel:        return GTK_BUTTONS_OK_CANCEL;
                case DialogButtons::YesNo:           return GTK_BUTTONS_YES_NO;
                case DialogButtons::YesNoCancel:     return GTK_BUTTONS_NONE; // Custom handling
                case DialogButtons::RetryCancel:     return GTK_BUTTONS_NONE; // Custom handling
                case DialogButtons::AbortRetryIgnore: return GTK_BUTTONS_NONE; // Custom handling
                default:                             return GTK_BUTTONS_OK;
            }
        }

// Convert GTK response to DialogResult
        DialogResult FromGtkResponse(gint response) {
            switch (response) {
                case GTK_RESPONSE_OK:
                case GTK_RESPONSE_ACCEPT:
                    return DialogResult::OK;
                case GTK_RESPONSE_CANCEL:
                case GTK_RESPONSE_DELETE_EVENT:
                    return DialogResult::Cancel;
                case GTK_RESPONSE_YES:
                    return DialogResult::Yes;
                case GTK_RESPONSE_NO:
                    return DialogResult::No;
                case GTK_RESPONSE_CLOSE:
                    return DialogResult::Close;
                default:
                    return DialogResult::Cancel;
            }
        }

// Convert FileFilter extensions to GTK filter patterns
        void AddFilterPatterns(GtkFileFilter* filter, const FileFilter& fileFilter) {
            for (const auto& ext : fileFilter.extensions) {
                if (ext == "*") {
                    gtk_file_filter_add_pattern(filter, "*");
                } else {
                    std::string pattern = "*." + ext;
                    gtk_file_filter_add_pattern(filter, pattern.c_str());
                }
            }
        }

        // A Save chooser's filters next to the FileFilters they were made
        // from, for the filter-change handler below.
        struct SaveFilterList {
            const std::vector<FileFilter>* filters = nullptr;
            std::vector<GtkFileFilter*> gtkFilters;   // in the order of *filters
            std::string defaultExtension;             // FileDialogOptions::defaultExtension
        };

        // GTK's Save file chooser does NOT rewrite the extension in the name
        // entry when the user picks a different "Dateityp"/file-type filter, so
        // the filename keeps whatever extension it started with. We fix that
        // ourselves: on every filter change the name takes the newly selected
        // type's extension (ApplySaveExtension), the same rule the name
        // follows when it is accepted.
        void OnSaveFilterChanged(GObject* chooserObj, GParamSpec*, gpointer data) {
            const auto* list = static_cast<const SaveFilterList*>(data);
            GtkFileChooser* chooser = GTK_FILE_CHOOSER(chooserObj);
            GtkFileFilter* filter = gtk_file_chooser_get_filter(chooser);
            if (!list || !list->filters || !filter) return;

            gchar* current = gtk_file_chooser_get_current_name(chooser);
            if (!current) return;
            const std::string name = current;
            g_free(current);
            if (name.empty()) return;

            for (size_t i = 0; i < list->gtkFilters.size(); ++i) {
                if (list->gtkFilters[i] != filter) continue;
                const std::string renamed = ApplyDefaultExtension(
                        ApplySaveExtension(name, (*list->filters)[i], *list->filters),
                        list->defaultExtension);
                if (renamed != name) gtk_file_chooser_set_current_name(chooser, renamed.c_str());
                return;
            }
        }

    } // anonymous namespace

// ===== MESSAGE DIALOGS =====

    DialogResult UltraCanvasNativeDialogs::ShowInfo(
            const std::string& message,
            const std::string& title,
            UltraCanvasWindowBase*  parent) {
        return ShowMessage(message, title, DialogType::Information, DialogButtons::OK, parent);
    }

    DialogResult UltraCanvasNativeDialogs::ShowWarning(
            const std::string& message,
            const std::string& title,
            UltraCanvasWindowBase*  parent) {
        return ShowMessage(message, title, DialogType::Warning, DialogButtons::OK, parent);
    }

    DialogResult UltraCanvasNativeDialogs::ShowError(
            const std::string& message,
            const std::string& title,
            UltraCanvasWindowBase*  parent) {
        return ShowMessage(message, title, DialogType::Error, DialogButtons::OK, parent);
    }

    DialogResult UltraCanvasNativeDialogs::ShowQuestion(
            const std::string& message,
            const std::string& title,
            DialogButtons buttons,
            UltraCanvasWindowBase*  parent) {
        return ShowMessage(message, title, DialogType::Question, buttons, parent);
    }

    DialogResult UltraCanvasNativeDialogs::ShowMessage(
            const std::string& message,
            const std::string& title,
            DialogType type,
            DialogButtons buttons,
            UltraCanvasWindowBase*  parent) {

        if (!EnsureGtkInitialized()) return DialogResult::Cancel;

        GtkMessageType gtkType = ToGtkMessageType(type);
        GtkButtonsType gtkButtons = ToGtkButtonsType(buttons);

        // GTK-level parent stays null; the real X11 parent is applied below.
        GtkWindow* parentWindow = nullptr;

        GtkWidget* dialog = gtk_message_dialog_new(
                parentWindow,
                static_cast<GtkDialogFlags>(GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT),
                gtkType,
                gtkButtons,
                "%s",
                message.c_str()
        );

        gtk_window_set_title(GTK_WINDOW(dialog), title.c_str());

        // Parent + make modal to the owning window (keep-above fallback if none).
        ParentDialogToWindow(dialog, parent);

        // Add custom buttons for special cases
        if (buttons == DialogButtons::YesNoCancel) {
            gtk_dialog_add_buttons(GTK_DIALOG(dialog),
                                   "Yes", GTK_RESPONSE_YES,
                                   "No", GTK_RESPONSE_NO,
                                   "Cancel", GTK_RESPONSE_CANCEL,
                                   nullptr);
        } else if (buttons == DialogButtons::RetryCancel) {
            gtk_dialog_add_buttons(GTK_DIALOG(dialog),
                                   "Retry", GTK_RESPONSE_OK,
                                   "Cancel", GTK_RESPONSE_CANCEL,
                                   nullptr);
        } else if (buttons == DialogButtons::AbortRetryIgnore) {
            gtk_dialog_add_buttons(GTK_DIALOG(dialog),
                                   "Abort", GTK_RESPONSE_REJECT,
                                   "Retry", GTK_RESPONSE_OK,
                                   "Ignore", GTK_RESPONSE_ACCEPT,
                                   nullptr);
        }

        gint response = RunGtkDialog(dialog);
        gtk_widget_destroy(dialog);
        FinishNativeDialog();

        // Handle special button mappings
        if (buttons == DialogButtons::AbortRetryIgnore) {
            switch (response) {
                case GTK_RESPONSE_REJECT: return DialogResult::Abort;
                case GTK_RESPONSE_OK:     return DialogResult::Retry;
                case GTK_RESPONSE_ACCEPT: return DialogResult::Ignore;
                default:                  return DialogResult::Cancel;
            }
        }
        if (buttons == DialogButtons::RetryCancel) {
            if (response == GTK_RESPONSE_OK) return DialogResult::Retry;
        }

        return FromGtkResponse(response);
    }

// ===== CONFIRMATION DIALOGS =====

    bool UltraCanvasNativeDialogs::Confirm(
            const std::string& message,
            const std::string& title,
            UltraCanvasWindowBase*  parent) {
        DialogResult result = ShowMessage(message, title,
                                          DialogType::Question, DialogButtons::OKCancel, parent);
        return result == DialogResult::OK;
    }

    bool UltraCanvasNativeDialogs::ConfirmYesNo(
            const std::string& message,
            const std::string& title,
            UltraCanvasWindowBase*  parent) {
        DialogResult result = ShowMessage(message, title,
                                          DialogType::Question, DialogButtons::YesNo, parent);
        return result == DialogResult::Yes;
    }

// ===== FILE DIALOGS =====

    std::string UltraCanvasNativeDialogs::OpenFile(
            const std::string& title,
            const std::vector<FileFilter>& filters,
            const std::string& initialDir,
            UltraCanvasWindowBase*  parent) {

        FileDialogOptions options;
        options.title = title;
        options.filters = filters;
        options.initialDirectory = initialDir;
        options.parentWindow = parent;
        return OpenFile(options);
    }

    std::string UltraCanvasNativeDialogs::OpenFile(const FileDialogOptions& options) {
        if (!EnsureGtkInitialized()) return {};

        // GTK-level parent stays null; the real X11 parent is applied below.
        GtkWindow* parentWindow = nullptr;

        GtkWidget* dialog = gtk_file_chooser_dialog_new(
                options.title.empty() ? "Open File" : options.title.c_str(),
                parentWindow,
                GTK_FILE_CHOOSER_ACTION_OPEN,
                "_Cancel", GTK_RESPONSE_CANCEL,
                "_Open", GTK_RESPONSE_ACCEPT,
                nullptr
        );

        // Parent + make modal to the owning window (keep-above fallback if none).
        ParentDialogToWindow(dialog, options.parentWindow);

        GtkFileChooser* chooser = GTK_FILE_CHOOSER(dialog);

        // Set initial directory
        if (!options.initialDirectory.empty()) {
            gtk_file_chooser_set_current_folder(chooser, options.initialDirectory.c_str());
        }

        // Set show hidden files
        gtk_file_chooser_set_show_hidden(chooser, options.showHiddenFiles);

        // Add file filters
        for (const auto& filter : options.filters) {
            GtkFileFilter* gtkFilter = gtk_file_filter_new();
            gtk_file_filter_set_name(gtkFilter, filter.ToDisplayString().c_str());
            AddFilterPatterns(gtkFilter, filter);
            gtk_file_chooser_add_filter(chooser, gtkFilter);
        }

        // Add "All Files" filter if no filters specified
        if (options.filters.empty()) {
            GtkFileFilter* allFilter = gtk_file_filter_new();
            gtk_file_filter_set_name(allFilter, "All Files");
            gtk_file_filter_add_pattern(allFilter, "*");
            gtk_file_chooser_add_filter(chooser, allFilter);
        }

        std::string result;
        if (RunGtkDialog(dialog) == GTK_RESPONSE_ACCEPT) {
            char* filename = gtk_file_chooser_get_filename(chooser);
            if (filename) {
                result = filename;
                g_free(filename);
            }
        }

        gtk_widget_destroy(dialog);
        FinishNativeDialog();

        return result;
    }

    std::vector<std::string> UltraCanvasNativeDialogs::OpenMultipleFiles(
            const std::string& title,
            const std::vector<FileFilter>& filters,
            const std::string& initialDir,
            UltraCanvasWindowBase*  parent) {

        FileDialogOptions options;
        options.title = title;
        options.filters = filters;
        options.initialDirectory = initialDir;
        options.parentWindow = parent;
        return OpenMultipleFiles(options);
    }

    std::vector<std::string> UltraCanvasNativeDialogs::OpenMultipleFiles(const FileDialogOptions& options) {
        if (!EnsureGtkInitialized()) return {};

        // GTK-level parent stays null; the real X11 parent is applied below.
        GtkWindow* parentWindow = nullptr;

        GtkWidget* dialog = gtk_file_chooser_dialog_new(
                options.title.empty() ? "Open Files" : options.title.c_str(),
                parentWindow,
                GTK_FILE_CHOOSER_ACTION_OPEN,
                "_Cancel", GTK_RESPONSE_CANCEL,
                "_Open", GTK_RESPONSE_ACCEPT,
                nullptr
        );

        // Parent + make modal to the owning window (keep-above fallback if none).
        ParentDialogToWindow(dialog, options.parentWindow);

        GtkFileChooser* chooser = GTK_FILE_CHOOSER(dialog);

        // Enable multiple selection
        gtk_file_chooser_set_select_multiple(chooser, TRUE);

        // Set initial directory
        if (!options.initialDirectory.empty()) {
            gtk_file_chooser_set_current_folder(chooser, options.initialDirectory.c_str());
        }

        // Set show hidden files
        gtk_file_chooser_set_show_hidden(chooser, options.showHiddenFiles);

        // Add file filters
        for (const auto& filter : options.filters) {
            GtkFileFilter* gtkFilter = gtk_file_filter_new();
            gtk_file_filter_set_name(gtkFilter, filter.ToDisplayString().c_str());
            AddFilterPatterns(gtkFilter, filter);
            gtk_file_chooser_add_filter(chooser, gtkFilter);
        }

        // Add "All Files" filter if no filters specified
        if (options.filters.empty()) {
            GtkFileFilter* allFilter = gtk_file_filter_new();
            gtk_file_filter_set_name(allFilter, "All Files");
            gtk_file_filter_add_pattern(allFilter, "*");
            gtk_file_chooser_add_filter(chooser, allFilter);
        }

        std::vector<std::string> results;
        if (RunGtkDialog(dialog) == GTK_RESPONSE_ACCEPT) {
            GSList* filenames = gtk_file_chooser_get_filenames(chooser);
            GSList* iter = filenames;
            while (iter) {
                char* filename = static_cast<char*>(iter->data);
                if (filename) {
                    results.push_back(filename);
                    g_free(filename);
                }
                iter = iter->next;
            }
            g_slist_free(filenames);
        }

        gtk_widget_destroy(dialog);
        FinishNativeDialog();

        return results;
    }

    std::string UltraCanvasNativeDialogs::SaveFile(
            const std::string& title,
            const std::vector<FileFilter>& filters,
            const std::string& initialDir,
            const std::string& defaultFileName,
            UltraCanvasWindowBase*  parent) {

        FileDialogOptions options;
        options.title = title;
        options.filters = filters;
        options.initialDirectory = initialDir;
        options.defaultFileName = defaultFileName;
        options.parentWindow = parent;
        return SaveFile(options);
    }

    std::string UltraCanvasNativeDialogs::SaveFile(const FileDialogOptions& options) {
        if (!EnsureGtkInitialized()) return {};

        // GTK-level parent stays null; the real X11 parent is applied below.
        GtkWindow* parentWindow = nullptr;

        GtkWidget* dialog = gtk_file_chooser_dialog_new(
                options.title.empty() ? "Save File" : options.title.c_str(),
                parentWindow,
                GTK_FILE_CHOOSER_ACTION_SAVE,
                "_Cancel", GTK_RESPONSE_CANCEL,
                "_Save", GTK_RESPONSE_ACCEPT,
                nullptr
        );

        // Parent + make modal to the owning window (keep-above fallback if none).
        ParentDialogToWindow(dialog, options.parentWindow);

        GtkFileChooser* chooser = GTK_FILE_CHOOSER(dialog);

        // Enable overwrite confirmation
        gtk_file_chooser_set_do_overwrite_confirmation(chooser, TRUE);

        // Set initial directory
        if (!options.initialDirectory.empty()) {
            gtk_file_chooser_set_current_folder(chooser, options.initialDirectory.c_str());
        }

        // Set default filename
        if (!options.defaultFileName.empty()) {
            gtk_file_chooser_set_current_name(chooser, options.defaultFileName.c_str());
        }

        // Set show hidden files
        gtk_file_chooser_set_show_hidden(chooser, options.showHiddenFiles);

        // Add file filters, remembered next to options.filters so the
        // chooser's choice can be read back as a FileFilter.
        SaveFilterList filterList;
        filterList.filters = &options.filters;
        filterList.defaultExtension = options.defaultExtension;
        std::vector<GtkFileFilter*>& gtkFilters = filterList.gtkFilters;
        for (const auto& filter : options.filters) {
            GtkFileFilter* gtkFilter = gtk_file_filter_new();
            gtkFilters.push_back(gtkFilter);
            gtk_file_filter_set_name(gtkFilter, filter.ToDisplayString().c_str());
            AddFilterPatterns(gtkFilter, filter);
            gtk_file_chooser_add_filter(chooser, gtkFilter);
        }

        // Add "All Files" filter if no filters specified
        if (options.filters.empty()) {
            GtkFileFilter* allFilter = gtk_file_filter_new();
            gtk_file_filter_set_name(allFilter, "All Files");
            gtk_file_filter_add_pattern(allFilter, "*");
            gtk_file_chooser_add_filter(chooser, allFilter);
        }

        // Open on the type of the suggested name, not on the first in the
        // list: "photo.jpg" offered under PNG would be saved as "photo.png".
        if (!options.defaultFileName.empty() && !gtkFilters.empty() &&
            ApplySaveExtension(options.defaultFileName, options.filters.front(),
                               options.filters) != options.defaultFileName) {
            const int named = FindFilterForName(options.defaultFileName, options.filters);
            if (named >= 0) gtk_file_chooser_set_filter(chooser, gtkFilters[named]);
        }

        // Keep the filename's extension in sync with the selected file type.
        // Connected after the filters are added so priming the default filter
        // doesn't rewrite the caller-supplied default filename.
        g_signal_connect(chooser, "notify::filter",
                         G_CALLBACK(OnSaveFilterChanged), &filterList);

        std::string result;
        while (RunGtkDialog(dialog) == GTK_RESPONSE_ACCEPT) {
            char* filename = gtk_file_chooser_get_filename(chooser);
            if (!filename) break;
            const std::string accepted = filename;
            g_free(filename);

            // GTK hands back the name as typed: give it the chosen type's
            // extension (ApplySaveExtension), as the other platforms do.
            std::string named = accepted;
            GtkFileFilter* chosen = gtk_file_chooser_get_filter(chooser);
            for (size_t i = 0; i < gtkFilters.size(); ++i) {
                if (gtkFilters[i] == chosen) {
                    named = ApplySaveExtension(accepted, options.filters[i], options.filters);
                    break;
                }
            }
            // A type that names no extension (All files) leaves a bare name
            // bare: the caller's default extension, if it gave one, goes on.
            named = ApplyDefaultExtension(named, options.defaultExtension);
            // GTK asked about replacing the name it was given; a different
            // name that is already a file needs asking about too. No leaves
            // the chooser open on that name.
            std::error_code ec;
            if (named != accepted && std::filesystem::exists(PathFromUtf8(named), ec)) {
                const std::string leaf = PathToUtf8(PathFromUtf8(named).filename());
                GtkWidget* ask = gtk_message_dialog_new(
                        GTK_WINDOW(dialog), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                        GTK_BUTTONS_YES_NO, "\"%s\" already exists.", leaf.c_str());
                gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(ask),
                        "Do you want to replace it?");
                const bool replace = RunGtkDialog(ask) == GTK_RESPONSE_YES;
                gtk_widget_destroy(ask);
                if (!replace) {
                    gtk_file_chooser_set_current_name(chooser, leaf.c_str());
                    continue;
                }
            }
            result = named;
            break;
        }

        gtk_widget_destroy(dialog);
        FinishNativeDialog();

        return result;
    }

    std::string UltraCanvasNativeDialogs::SelectFolder(
            const std::string& title,
            const std::string& initialDir,
            UltraCanvasWindowBase*  parent) {

        if (!EnsureGtkInitialized()) return {};

        // GTK-level parent stays null; the real X11 parent is applied below.
        GtkWindow* parentWindow = nullptr;

        GtkWidget* dialog = gtk_file_chooser_dialog_new(
                title.empty() ? "Select Folder" : title.c_str(),
                parentWindow,
                GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
                "_Cancel", GTK_RESPONSE_CANCEL,
                "_Select", GTK_RESPONSE_ACCEPT,
                nullptr
        );

        // Parent + make modal to the owning window (keep-above fallback if none).
        ParentDialogToWindow(dialog, parent);

        GtkFileChooser* chooser = GTK_FILE_CHOOSER(dialog);

        // Set initial directory
        if (!initialDir.empty()) {
            gtk_file_chooser_set_current_folder(chooser, initialDir.c_str());
        }

        std::string result;
        if (RunGtkDialog(dialog) == GTK_RESPONSE_ACCEPT) {
            char* folder = gtk_file_chooser_get_filename(chooser);
            if (folder) {
                result = folder;
                g_free(folder);
            }
        }

        gtk_widget_destroy(dialog);
        FinishNativeDialog();

        return result;
    }

// ===== INPUT DIALOGS =====

    NativeInputResult UltraCanvasNativeDialogs::InputText(
            const std::string& prompt,
            const std::string& title,
            const std::string& defaultValue,
            UltraCanvasWindowBase*  parent) {

        NativeInputDialogOptions options;
        options.prompt = prompt;
        options.title = title;
        options.defaultValue = defaultValue;
        options.parentWindow = parent;
        return InputText(options);
    }

    NativeInputResult UltraCanvasNativeDialogs::InputText(const NativeInputDialogOptions& options) {
        NativeInputResult result;
        result.result = DialogResult::Cancel;

        if (!EnsureGtkInitialized()) return result;

        // GTK-level parent stays null; the real X11 parent is applied below.
        GtkWindow* parentWindow = nullptr;

        // Create dialog
        GtkWidget* dialog = gtk_dialog_new_with_buttons(
                options.title.c_str(),
                parentWindow,
                static_cast<GtkDialogFlags>(GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT),
                "_Cancel", GTK_RESPONSE_CANCEL,
                "_OK", GTK_RESPONSE_OK,
                nullptr
        );

        // Parent + make modal to the owning window (keep-above fallback if none).
        ParentDialogToWindow(dialog, options.parentWindow);

        gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);

        // Get content area
        GtkWidget* contentArea = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
        gtk_container_set_border_width(GTK_CONTAINER(contentArea), 10);

        // Create vertical box for content
        GtkWidget* vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_container_add(GTK_CONTAINER(contentArea), vbox);

        // Add prompt label
        if (!options.prompt.empty()) {
            GtkWidget* label = gtk_label_new(options.prompt.c_str());
            gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
            gtk_box_pack_start(GTK_BOX(vbox), label, FALSE, FALSE, 0);
        }

        // Add text entry
        GtkWidget* entry = gtk_entry_new();
        if (!options.defaultValue.empty()) {
            gtk_entry_set_text(GTK_ENTRY(entry), options.defaultValue.c_str());
        }
        if (options.password) {
            gtk_entry_set_visibility(GTK_ENTRY(entry), FALSE);
            gtk_entry_set_input_purpose(GTK_ENTRY(entry), GTK_INPUT_PURPOSE_PASSWORD);
        }
        gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
        gtk_box_pack_start(GTK_BOX(vbox), entry, FALSE, FALSE, 0);

        // Set minimum dialog size
        gtk_window_set_default_size(GTK_WINDOW(dialog), 300, -1);

        gtk_widget_show_all(dialog);

        if (RunGtkDialog(dialog) == GTK_RESPONSE_OK) {
            result.result = DialogResult::OK;
            result.value = gtk_entry_get_text(GTK_ENTRY(entry));
        }

        gtk_widget_destroy(dialog);
        FinishNativeDialog();

        return result;
    }

    NativeInputResult UltraCanvasNativeDialogs::InputPassword(
            const std::string& prompt,
            const std::string& title,
            UltraCanvasWindowBase*  parent) {

        NativeInputDialogOptions options;
        options.prompt = prompt;
        options.title = title;
        options.password = true;
        options.parentWindow = parent;
        return InputText(options);
    }

// ===== CONVENIENCE FUNCTIONS =====

    std::string UltraCanvasNativeDialogs::GetInput(
            const std::string& prompt,
            const std::string& title,
            const std::string& defaultValue,
            UltraCanvasWindowBase*  parent) {

        NativeInputResult result = InputText(prompt, title, defaultValue, parent);
        return result.IsOK() ? result.value : "";
    }

    std::string UltraCanvasNativeDialogs::GetPassword(
            const std::string& prompt,
            const std::string& title,
            UltraCanvasWindowBase*  parent) {

        NativeInputResult result = InputPassword(prompt, title, parent);
        return result.IsOK() ? result.value : "";
    }

    namespace {

// ===== GTK PRINT SETTINGS → IOPrintOptions =====
// GTK and IODeviceManager describe the same dialog in different units and
// enums. Everything below is that translation and nothing else; what the
// settings then *do* is PrinterDevice's business, which is why none of this
// prints anything.

        // GTK quotes paper in millimetres as a double; the printer vocabulary
        // uses hundredths of a millimetre as an integer, so a page is exact
        // arithmetic at 1200 dpi rather than a float that nearly adds up.
        int MmToHundredths(double mm) {
            return static_cast<int>(mm * 100.0 + 0.5);
        }

        IOPrintOrientation OrientationFromGtk(GtkPageOrientation orientation) {
            switch (orientation) {
                case GTK_PAGE_ORIENTATION_LANDSCAPE:
                    return IOPrintOrientation::Landscape;
                case GTK_PAGE_ORIENTATION_REVERSE_PORTRAIT:
                    return IOPrintOrientation::ReversePortrait;
                case GTK_PAGE_ORIENTATION_REVERSE_LANDSCAPE:
                    return IOPrintOrientation::ReverseLandscape;
                case GTK_PAGE_ORIENTATION_PORTRAIT:
                default:
                    return IOPrintOrientation::Portrait;
            }
        }

        IOPrintQuality QualityFromGtk(GtkPrintQuality quality) {
            switch (quality) {
                case GTK_PRINT_QUALITY_DRAFT: return IOPrintQuality::Draft;
                case GTK_PRINT_QUALITY_LOW:   return IOPrintQuality::Draft;
                case GTK_PRINT_QUALITY_HIGH:  return IOPrintQuality::High;
                case GTK_PRINT_QUALITY_NORMAL:
                default:                      return IOPrintQuality::Normal;
            }
        }

        // GTK's own CUPS backend maps HORIZONTAL to two-sided-long-edge and
        // VERTICAL to two-sided-short-edge. The names read backwards - the
        // axis is the one the sheet is flipped about, not the bound edge - so
        // it is worth following GTK rather than the intuition.
        IODuplexMode DuplexFromGtk(GtkPrintDuplex duplex) {
            switch (duplex) {
                case GTK_PRINT_DUPLEX_HORIZONTAL: return IODuplexMode::LongEdge;
                case GTK_PRINT_DUPLEX_VERTICAL:   return IODuplexMode::ShortEdge;
                case GTK_PRINT_DUPLEX_SIMPLEX:
                default:                          return IODuplexMode::OneSided;
            }
        }

        void ReadPageSetup(GtkPageSetup* setup, IOPageSetup& page) {
            if (!setup) return;

            page.orientation = OrientationFromGtk(gtk_page_setup_get_orientation(setup));

            GtkPaperSize* paper = gtk_page_setup_get_paper_size(setup);
            if (!paper) return;

            // The paper size's own width and height, which are always
            // portrait; the orientation above is what turns the sheet, and
            // taking it from the page setup's rotated measurements as well
            // would apply it twice.
            const IOPaperDimensions dimensions{
                MmToHundredths(gtk_paper_size_get_width(paper, GTK_UNIT_MM)),
                MmToHundredths(gtk_paper_size_get_height(paper, GTK_UNIT_MM))};

            page.paperSize = IOPaperSizeFromDimensions(dimensions.widthHundredthsMM,
                                                       dimensions.heightHundredthsMM);
            if (page.paperSize == IOPaperSize::Unknown) {
                // A size with no name in our table is still a size the
                // printer offered, so it is carried by its measurements
                // rather than substituted for A4.
                page.paperSize = IOPaperSize::Custom;
                page.customSize = dimensions;
            }

            page.margins.leftHundredthsMM =
                MmToHundredths(gtk_page_setup_get_left_margin(setup, GTK_UNIT_MM));
            page.margins.rightHundredthsMM =
                MmToHundredths(gtk_page_setup_get_right_margin(setup, GTK_UNIT_MM));
            page.margins.topHundredthsMM =
                MmToHundredths(gtk_page_setup_get_top_margin(setup, GTK_UNIT_MM));
            page.margins.bottomHundredthsMM =
                MmToHundredths(gtk_page_setup_get_bottom_margin(setup, GTK_UNIT_MM));
        }

        std::vector<int> ReadPageRanges(GtkPrintSettings* settings) {
            std::vector<int> pages;
            if (gtk_print_settings_get_print_pages(settings) != GTK_PRINT_PAGES_RANGES) {
                return pages;   // ALL, CURRENT or SELECTION: no explicit list
            }

            gint count = 0;
            GtkPageRange* ranges = gtk_print_settings_get_page_ranges(settings, &count);
            if (!ranges) return pages;

            // GTK page ranges are 0-based and inclusive, and the dialog does
            // not know the document's length, so nothing stops a user typing
            // a range wider than any document. The cap keeps a slip of the
            // keyboard from turning into a multi-gigabyte vector; pages past
            // the end are dropped when the range meets the paginated
            // document anyway.
            constexpr int kMaxPages = 100000;

            for (gint i = 0; i < count && static_cast<int>(pages.size()) < kMaxPages; ++i) {
                const int first = ranges[i].start + 1;
                const int last = ranges[i].end + 1;
                for (int page = std::max(first, 1);
                     page <= last && static_cast<int>(pages.size()) < kMaxPages;
                     ++page) {
                    pages.push_back(page);
                }
            }

            g_free(ranges);
            return pages;
        }

        void ReadSettings(GtkPrintSettings* settings, NativePrintResult& chosen) {
            if (!settings) return;

            chosen.options.copies = std::max(1, gtk_print_settings_get_n_copies(settings));
            chosen.options.collate = gtk_print_settings_get_collate(settings) != FALSE;
            chosen.options.quality = QualityFromGtk(gtk_print_settings_get_quality(settings));
            chosen.options.duplex = DuplexFromGtk(gtk_print_settings_get_duplex(settings));

            // The dialog's colour choice is passed on as the user made it.
            // PrinterDevice resolves it against the printer afterwards and
            // says so when it substitutes, which is a better place to discover
            // a mono printer than here.
            chosen.options.colorMode = gtk_print_settings_get_use_color(settings)
                                           ? IOPrinterColorMode::Color
                                           : IOPrinterColorMode::Grayscale;

            const int dpi = gtk_print_settings_get_resolution(settings);
            if (dpi > 0) {
                chosen.options.resolutionMode = IOResolutionMode::Custom;
                chosen.options.customResolution = IOResolution{dpi, dpi};
            }

            chosen.pageRange = ReadPageRanges(settings);

            // GTK sets an output URI when the user picks the "Print to File"
            // destination. Reported rather than acted on here; the caller
            // decides, and PrintTextWithSettings() refuses it by name instead
            // of spooling to a printer the user did not choose.
            if (const char* uri = gtk_print_settings_get(settings,
                                                        GTK_PRINT_SETTINGS_OUTPUT_URI)) {
                chosen.printToFile = true;
                chosen.outputFilePath = uri;
            }
        }

    }  // namespace

    NativePrintResult UltraCanvasNativeDialogs::RequestPrintSettings(
            const std::string& documentName,
            UltraCanvasWindowBase* parent) {

        NativePrintResult chosen;

        if (!EnsureGtkInitialized()) return chosen;

        // GTK-level parent stays null; the real X11 parent is applied below.
        GtkWindow* parentWindow = nullptr;

        GtkWidget* dialog = gtk_print_unix_dialog_new(
                documentName.empty() ? "Print" : documentName.c_str(),
                parentWindow
        );

        // Parent + make modal to the owning window (keep-above fallback if none).
        ParentDialogToWindow(dialog, parent);

        // Which capabilities this caller handles itself rather than leaving
        // to the backend. Unchanged, and deliberately short: everything here
        // is passed on to the printer through IOPrintOptions, so there is
        // nothing to claim. Page ranges need no flag - GtkPrintCapabilities
        // has none - the dialog always offers them, and until this slice
        // nothing read the answer back.
        GtkPrintCapabilities capabilities = (GtkPrintCapabilities) (
                GTK_PRINT_CAPABILITY_COPIES |
                GTK_PRINT_CAPABILITY_COLLATE |
                GTK_PRINT_CAPABILITY_REVERSE);

        gtk_print_unix_dialog_set_manual_capabilities(GTK_PRINT_UNIX_DIALOG(dialog), capabilities);

        if (RunGtkDialog(dialog) == GTK_RESPONSE_OK) {
            GtkPrintUnixDialog* printDialog = GTK_PRINT_UNIX_DIALOG(dialog);

            GtkPrinter* printer = gtk_print_unix_dialog_get_selected_printer(printDialog);
            GtkPrintSettings* settings = gtk_print_unix_dialog_get_settings(printDialog);

            // Owned by the dialog - not unreffed here, unlike the settings.
            GtkPageSetup* pageSetup = gtk_print_unix_dialog_get_page_setup(printDialog);

            if (printer) {
                if (const gchar* name = gtk_printer_get_name(printer)) {
                    chosen.printerName = name;
                }
            }

            ReadSettings(settings, chosen);
            ReadPageSetup(pageSetup, chosen.options.page);

            if (settings) g_object_unref(settings);

            // A confirmed dialog that named no printer is not a choice we can
            // act on, so it is reported as a cancellation rather than as an
            // OK with an empty name that fails one layer later.
            chosen.accepted = !chosen.printerName.empty();
        }

        gtk_widget_destroy(dialog);
        FinishNativeDialog();

        return chosen;
    }

    bool UltraCanvasNativeDialogs::ShowPrintDialog(
            const std::string& documentName,
            const std::string& textContent,
            UltraCanvasWindowBase* parent) {

        // The job goes through PrinterDevice, so the copies, collation, paper
        // size, orientation, duplex and page range the user just chose are
        // the ones the queue receives. The version this replaces read the
        // same settings out of the dialog, used none of them, and ran
        // `lpr -P <name>` through system() with the printer's name inside the
        // command line.
        return PrintTextWithDialog(documentName, textContent, parent).success;
    }

} // namespace UltraCanvas

#endif // __linux__