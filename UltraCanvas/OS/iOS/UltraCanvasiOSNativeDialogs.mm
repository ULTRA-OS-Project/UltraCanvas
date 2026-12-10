// OS/iOS/UltraCanvasiOSNativeDialogs.mm
// UltraCanvasNativeDialogs on iOS.
//
// Messages, questions and text input are UIAlertControllers. UIKit answers
// them through a callback, while this API returns the answer, so - as the
// Android backend does - the call presents the alert and pumps the main run
// loop until a button was tapped. Opening a file is the document picker
// (UIDocumentPickerViewController), the same way: the picked documents are
// copied into the app's sandbox (asCopy), so the caller gets plain paths it
// can read, as Android's SAF copies do. Saving is SaveContent through the
// picker's export mode (the path-returning SaveFile stays a stub, below), and
// SelectFolder opens a folder with security-scoped access, and hands the
// picked URL to FolderAccess, which can keep it past this launch.
// Version: 1.3.0 - SelectFolder notes the picked folder for FolderAccess::Remember
// Version: 1.2.0 - SaveContent (export) and SelectFolder through the document picker
// Version: 1.1.0 - OpenFile and OpenMultipleFiles through the document picker
// Version: 1.0.0
// Last Modified: 2026-11-24
// Author: UltraCanvas Framework

#include "UltraCanvasNativeDialogs.h"
#include "UltraCanvasWindow.h"
#include "UltraCanvasiOSWindow.h"
#include "UltraCanvasDebug.h"
#include "UltraLocalisation/UltraLocalisation.h"

#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <string>
#include <vector>

// The document picker's answer: the picked documents' paths, or none.
@interface UltraCanvasiOSPickerDelegate : NSObject <UIDocumentPickerDelegate>
@property (nonatomic) BOOL done;
@property (nonatomic, strong) NSArray<NSURL*>* urls;
@end

@implementation UltraCanvasiOSPickerDelegate
- (void)documentPicker:(UIDocumentPickerViewController*)controller
        didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls {
    self.urls = urls;
    self.done = YES;
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController*)controller {
    self.urls = @[];
    self.done = YES;
}
@end

namespace UltraCanvas {

    namespace {

        NSString* ToNS(const std::string& text) {
            NSString* value = [NSString stringWithUTF8String:text.c_str()];
            return value ? value : @"";
        }

        // The view controller an alert is presented from: the root one, or
        // whatever it is already presenting.
        UIViewController* PresentingController() {
            UIView* root = (__bridge UIView*)GetiOSRootView();
            UIViewController* controller = root.window.rootViewController;
            while (controller.presentedViewController) controller = controller.presentedViewController;
            return controller;
        }

        // Present `alert` and run the main run loop until `isDone` answers
        // true (one of its actions ran). A block rather than a bool&: the
        // actions' __block flag moves to the heap when they are copied.
        // Returns false when there is nothing to present it from.
        bool RunModal(UIAlertController* alert, bool (^isDone)(void)) {
            UIViewController* controller = PresentingController();
            if (!controller) {
                debugOutput << "UltraCanvas iOS: no view controller to present a dialog from"
                            << std::endl;
                return false;
            }
            [controller presentViewController:alert animated:YES completion:nil];
            while (!isDone()) {
                @autoreleasepool {
                    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
                }
            }
            return true;
        }

        struct ButtonSpec {
            std::string label;
            DialogResult result;
            UIAlertActionStyle style;
        };

        std::vector<ButtonSpec> ButtonsFor(DialogButtons buttons) {
            switch (buttons) {
                case DialogButtons::OKCancel:
                    return {{Tr("OK"), DialogResult::OK, UIAlertActionStyleDefault},
                            {Tr("Cancel"), DialogResult::Cancel, UIAlertActionStyleCancel}};
                case DialogButtons::YesNo:
                    return {{Tr("Yes"), DialogResult::Yes, UIAlertActionStyleDefault},
                            {Tr("No"), DialogResult::No, UIAlertActionStyleCancel}};
                case DialogButtons::YesNoCancel:
                    return {{Tr("Yes"), DialogResult::Yes, UIAlertActionStyleDefault},
                            {Tr("No"), DialogResult::No, UIAlertActionStyleDefault},
                            {Tr("Cancel"), DialogResult::Cancel, UIAlertActionStyleCancel}};
                case DialogButtons::RetryCancel:
                    return {{Tr("Retry"), DialogResult::Retry, UIAlertActionStyleDefault},
                            {Tr("Cancel"), DialogResult::Cancel, UIAlertActionStyleCancel}};
                case DialogButtons::AbortRetryIgnore:
                    return {{Tr("Abort"), DialogResult::Abort, UIAlertActionStyleDestructive},
                            {Tr("Retry"), DialogResult::Retry, UIAlertActionStyleDefault},
                            {Tr("Ignore"), DialogResult::Ignore, UIAlertActionStyleDefault}};
                case DialogButtons::NoButtons:
                case DialogButtons::OK:
                default:
                    return {{Tr("OK"), DialogResult::OK, UIAlertActionStyleDefault}};
            }
        }

        // What a dialog that could not be shown answers: the safe button -
        // Cancel or No where there is one, never Yes to a question.
        DialogResult SafeAnswer(DialogButtons buttons) {
            switch (buttons) {
                case DialogButtons::OKCancel:
                case DialogButtons::YesNoCancel:
                case DialogButtons::RetryCancel: return DialogResult::Cancel;
                case DialogButtons::YesNo:       return DialogResult::No;
                case DialogButtons::AbortRetryIgnore: return DialogResult::Abort;
                default:                         return DialogResult::OK;
            }
        }

        // The content types a filter list allows: each extension's type, or
        // any item when the list is empty or has an "all files" entry.
        NSArray<UTType*>* ContentTypesFor(const std::vector<FileFilter>& filters) {
            NSMutableArray<UTType*>* types = [NSMutableArray array];
            for (const FileFilter& filter : filters) {
                for (std::string ext : filter.extensions) {
                    if (ext.rfind("*.", 0) == 0) ext = ext.substr(2);
                    else if (!ext.empty() && ext[0] == '.') ext = ext.substr(1);
                    if (ext.empty() || ext == "*") return @[ UTTypeItem ];
                    UTType* type = [UTType typeWithFilenameExtension:ToNS(ext)];
                    if (type && ![types containsObject:type]) [types addObject:type];
                }
            }
            if (types.count == 0) return @[ UTTypeItem ];
            return types;
        }

        // Present `picker` and wait for its answer: the URLs picked (or
        // exported to), none when cancelled or when there is nothing to
        // present it from.
        NSArray<NSURL*>* RunPicker(UIDocumentPickerViewController* picker) {
            UIViewController* presenter = PresentingController();
            if (!presenter) {
                debugOutput << "UltraCanvas iOS: no view controller to present the "
                               "document picker from" << std::endl;
                return @[];
            }
            UltraCanvasiOSPickerDelegate* delegate = [[UltraCanvasiOSPickerDelegate alloc] init];
            picker.delegate = delegate;   // weak: `delegate` lives to the end of this scope
            [presenter presentViewController:picker animated:YES completion:nil];
            while (!delegate.done) {
                @autoreleasepool {
                    CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
                }
            }
            return delegate.urls ? delegate.urls : @[];
        }

        std::string PathOf(NSURL* url) {
            const char* path = url.isFileURL ? url.path.fileSystemRepresentation : nullptr;
            return (path && *path) ? std::string(path) : std::string();
        }

        // Show the document picker for opening and wait for its answer: the
        // copied documents' paths (UTF-8), none when cancelled.
        std::vector<std::string> PickDocuments(const std::vector<FileFilter>& filters, bool multiple) {
            std::vector<std::string> paths;
            @autoreleasepool {
                UIDocumentPickerViewController* picker = [[UIDocumentPickerViewController alloc]
                        initForOpeningContentTypes:ContentTypesFor(filters) asCopy:YES];
                picker.allowsMultipleSelection = multiple;
                for (NSURL* url in RunPicker(picker)) {
                    const std::string path = PathOf(url);
                    if (!path.empty()) paths.push_back(path);
                }
            }
            return paths;
        }

        // The name a saved document gets: the suggested one, else
        // "Untitled", with the default extension when it has none.
        std::string ExportName(const FileDialogOptions& options) {
            std::string name = options.defaultFileName;
            const size_t slash = name.find_last_of('/');
            if (slash != std::string::npos) name = name.substr(slash + 1);
            if (name.empty()) name = "Untitled";
            if (name.find('.') == std::string::npos && !options.defaultExtension.empty()) {
                name += "." + options.defaultExtension;
            }
            return name;
        }

        std::string NotYet(const char* what) {
            debugOutput << "UltraCanvas iOS: native dialog '" << what
                        << "' cannot return a path outside the sandbox - returning Cancel "
                           "(save through UltraCanvasNativeDialogs::SaveContent)" << std::endl;
            return {};
        }

    } // namespace

// ===== MESSAGE DIALOGS =====

    DialogResult UltraCanvasNativeDialogs::ShowMessage(
            const std::string& message, const std::string& title,
            DialogType /*type*/, DialogButtons buttons, UltraCanvasWindowBase* /*parent*/) {
        @autoreleasepool {
            UIAlertController* alert = [UIAlertController
                    alertControllerWithTitle:(title.empty() ? nil : ToNS(title))
                                     message:ToNS(message)
                              preferredStyle:UIAlertControllerStyleAlert];
            __block bool done = false;
            __block DialogResult answer = SafeAnswer(buttons);
            for (const ButtonSpec& spec : ButtonsFor(buttons)) {
                const DialogResult result = spec.result;
                [alert addAction:[UIAlertAction actionWithTitle:ToNS(spec.label)
                                                          style:spec.style
                                                        handler:^(UIAlertAction*) {
                    answer = result;
                    done = true;
                }]];
            }
            if (!RunModal(alert, ^bool { return done; })) return SafeAnswer(buttons);
            return answer;
        }
    }

    DialogResult UltraCanvasNativeDialogs::ShowInfo(
            const std::string& message, const std::string& title, UltraCanvasWindowBase* parent) {
        return ShowMessage(message, title, DialogType::Information, DialogButtons::OK, parent);
    }

    DialogResult UltraCanvasNativeDialogs::ShowWarning(
            const std::string& message, const std::string& title, UltraCanvasWindowBase* parent) {
        return ShowMessage(message, title, DialogType::Warning, DialogButtons::OK, parent);
    }

    DialogResult UltraCanvasNativeDialogs::ShowError(
            const std::string& message, const std::string& title, UltraCanvasWindowBase* parent) {
        return ShowMessage(message, title, DialogType::Error, DialogButtons::OK, parent);
    }

    DialogResult UltraCanvasNativeDialogs::ShowQuestion(
            const std::string& message, const std::string& title,
            DialogButtons buttons, UltraCanvasWindowBase* parent) {
        return ShowMessage(message, title, DialogType::Question, buttons, parent);
    }

// ===== CONFIRMATION DIALOGS =====

    bool UltraCanvasNativeDialogs::Confirm(
            const std::string& message, const std::string& title, UltraCanvasWindowBase* parent) {
        return ShowMessage(message, title, DialogType::Question,
                           DialogButtons::OKCancel, parent) == DialogResult::OK;
    }

    bool UltraCanvasNativeDialogs::ConfirmYesNo(
            const std::string& message, const std::string& title, UltraCanvasWindowBase* parent) {
        return ShowMessage(message, title, DialogType::Question,
                           DialogButtons::YesNo, parent) == DialogResult::Yes;
    }

// ===== FILE DIALOGS =====

    std::string UltraCanvasNativeDialogs::OpenFile(
            const std::string&, const std::vector<FileFilter>& filters,
            const std::string&, UltraCanvasWindowBase*) {
        const std::vector<std::string> paths = PickDocuments(filters, false);
        return paths.empty() ? std::string() : paths.front();
    }

    std::string UltraCanvasNativeDialogs::OpenFile(const FileDialogOptions& options) {
        const std::vector<std::string> paths = PickDocuments(options.filters, false);
        return paths.empty() ? std::string() : paths.front();
    }

    std::vector<std::string> UltraCanvasNativeDialogs::OpenMultipleFiles(
            const std::string&, const std::vector<FileFilter>& filters,
            const std::string&, UltraCanvasWindowBase*) {
        return PickDocuments(filters, true);
    }

    std::vector<std::string> UltraCanvasNativeDialogs::OpenMultipleFiles(const FileDialogOptions& options) {
        return PickDocuments(options.filters, true);
    }

    std::string UltraCanvasNativeDialogs::SaveFile(
            const std::string&, const std::vector<FileFilter>&,
            const std::string&, const std::string&, UltraCanvasWindowBase*) {
        return NotYet("SaveFile");
    }

    std::string UltraCanvasNativeDialogs::SaveFile(const FileDialogOptions&) {
        return NotYet("SaveFile");
    }

    // A path-returning save cannot reach outside the sandbox on iOS: the
    // document picker takes a file that already exists and exports it, and
    // nothing tells this function when its caller has finished writing the
    // path it returned. Callers save through SaveContent, which has the
    // bytes up front (the reason Android's SaveFile is a stub too).
    // SaveContent: the bytes into a file of the suggested name in the app's
    // temporary folder, which the picker's export mode copies to where the
    // user chooses (Files, iCloud Drive, another app's folder). True when it
    // was exported, false when cancelled or the file could not be written.
    bool UltraCanvasNativeDialogs::SaveContent(const void* data, std::size_t size,
                                               const FileDialogOptions& options) {
        if (!data && size > 0) return false;
        @autoreleasepool {
            NSString* folder = [NSTemporaryDirectory() stringByAppendingPathComponent:
                    [NSString stringWithFormat:@"UltraCanvasExport-%@", [NSUUID UUID].UUIDString]];
            NSFileManager* files = [NSFileManager defaultManager];
            if (![files createDirectoryAtPath:folder withIntermediateDirectories:YES
                                   attributes:nil error:nil]) {
                return false;
            }
            NSURL* url = [NSURL fileURLWithPath:[folder stringByAppendingPathComponent:
                    ToNS(ExportName(options))]];
            NSData* bytes = [NSData dataWithBytes:data length:size];
            bool exported = false;
            if ([bytes writeToURL:url atomically:YES]) {
                UIDocumentPickerViewController* picker = [[UIDocumentPickerViewController alloc]
                        initForExportingURLs:@[ url ] asCopy:YES];
                exported = RunPicker(picker).count > 0;
            }
            [files removeItemAtPath:folder error:nil];
            return exported;
        }
    }

    // A folder the user picks, outside the sandbox: its path, readable and
    // writable for as long as the app runs (the security-scoped access is
    // started and kept - the API returns a path, and nothing tells it when
    // the caller is done with it).
    std::string UltraCanvasNativeDialogs::SelectFolder(
            const std::string&, const std::string&, UltraCanvasWindowBase*) {
        @autoreleasepool {
            UIDocumentPickerViewController* picker = [[UIDocumentPickerViewController alloc]
                    initForOpeningContentTypes:@[ UTTypeFolder ]];
            NSURL* url = RunPicker(picker).firstObject;
            if (!url) return {};
            if (![url startAccessingSecurityScopedResource]) {
                debugOutput << "UltraCanvas iOS: SelectFolder: no access to the folder picked"
                            << std::endl;
            }
            // FolderAccess::Remember keeps it past this launch from this URL.
            NoteiOSPickedFolder((__bridge void*)url);
            return PathOf(url);
        }
    }

// ===== INPUT DIALOGS =====

    NativeInputResult UltraCanvasNativeDialogs::InputText(const NativeInputDialogOptions& options) {
        NativeInputResult r;
        @autoreleasepool {
            UIAlertController* alert = [UIAlertController
                    alertControllerWithTitle:(options.title.empty() ? nil : ToNS(options.title))
                                     message:(options.prompt.empty() ? nil : ToNS(options.prompt))
                              preferredStyle:UIAlertControllerStyleAlert];
            const bool password = options.password;
            NSString* initial = ToNS(options.defaultValue);
            [alert addTextFieldWithConfigurationHandler:^(UITextField* field) {
                field.text = initial;
                field.secureTextEntry = password;
            }];
            __block bool done = false;
            __block bool accepted = false;
            __block std::string value;
            __weak UIAlertController* weakAlert = alert;
            [alert addAction:[UIAlertAction actionWithTitle:ToNS(Tr("OK"))
                                                      style:UIAlertActionStyleDefault
                                                    handler:^(UIAlertAction*) {
                NSString* text = weakAlert.textFields.firstObject.text;
                const char* utf8 = text.UTF8String;
                value = utf8 ? utf8 : "";
                accepted = true;
                done = true;
            }]];
            [alert addAction:[UIAlertAction actionWithTitle:ToNS(Tr("Cancel"))
                                                      style:UIAlertActionStyleCancel
                                                    handler:^(UIAlertAction*) {
                done = true;
            }]];
            if (RunModal(alert, ^bool { return done; }) && accepted) {
                r.result = DialogResult::OK;
                r.value = value;
            }
        }
        return r;
    }

    NativeInputResult UltraCanvasNativeDialogs::InputText(
            const std::string& prompt, const std::string& title,
            const std::string& defaultValue, UltraCanvasWindowBase* parent) {
        NativeInputDialogOptions options;
        options.title = title;
        options.prompt = prompt;
        options.defaultValue = defaultValue;
        options.parentWindow = parent;
        return InputText(options);
    }

    NativeInputResult UltraCanvasNativeDialogs::InputPassword(
            const std::string& prompt, const std::string& title, UltraCanvasWindowBase* parent) {
        NativeInputDialogOptions options;
        options.title = title;
        options.prompt = prompt;
        options.password = true;
        options.parentWindow = parent;
        return InputText(options);
    }

// ===== CONVENIENCE FUNCTIONS =====

    std::string UltraCanvasNativeDialogs::GetInput(
            const std::string& prompt, const std::string& title,
            const std::string& defaultValue, UltraCanvasWindowBase* parent) {
        NativeInputResult r = InputText(prompt, title, defaultValue, parent);
        return r.IsOK() ? r.value : std::string();
    }

    std::string UltraCanvasNativeDialogs::GetPassword(
            const std::string& prompt, const std::string& title, UltraCanvasWindowBase* parent) {
        NativeInputResult r = InputPassword(prompt, title, parent);
        return r.IsOK() ? r.value : std::string();
    }

// ===== PRINTING =====
// UIPrintInteractionController is a later phase; there is no IODeviceManager
// printer backend on iOS to send a job to either.

    NativePrintResult UltraCanvasNativeDialogs::RequestPrintSettings(
            const std::string&, UltraCanvasWindowBase*) {
        return NativePrintResult();
    }

    bool UltraCanvasNativeDialogs::ShowPrintDialog(
            const std::string&, const std::string&, UltraCanvasWindowBase*) {
        debugOutput << "UltraCanvas iOS: printing is not available yet" << std::endl;
        return false;
    }

} // namespace UltraCanvas
