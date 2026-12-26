// OS/Linux/UltraCanvasLinuxTrayIcon.cpp
// UltraCanvasTrayIcon on Linux and the BSDs: a StatusNotifierItem on the
// D-Bus session bus, with its menu as a com.canonical.dbusmenu - what KDE,
// Xfce, Cinnamon, MATE, UltraDesktop (UltraCanvasTrayHost) and GNOME with
// the AppIndicator extension show in their notification areas.
//
// How it goes:
//   - The icon owns a bus name of its own (org.kde.StatusNotifierItem-<pid>-<n>)
//     on a private connection, exports /StatusNotifierItem and /MenuBar on
//     it, and registers the name with org.kde.StatusNotifierWatcher. No
//     watcher on the bus is no notification area: Create says so.
//   - The desktop reads the properties (the picture as ARGB32 pixmaps in
//     network byte order, several sizes; the tooltip; the menu's path) and
//     the menu's layout; it sends Activate for a click and the menu's Event
//     "clicked" for an entry chosen - both reported to the shared core,
//     which takes them to the UI thread.
//   - A watcher that comes (a desktop starting, or starting again) is told
//     about the icon again; closing the connection takes the icon away, as
//     a program that ends does.
//
// Everything on the bus is served on the icon's own thread and GMainContext,
// so the UI thread never waits on the desktop. The UI thread hands changes
// over under the mutex and wakes the thread to announce them.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "UltraCanvasTrayIconBackend.h"
#include "UltraCanvasImage.h"

#include <gio/gio.h>

#include <atomic>
#include <cstdint>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <unistd.h>

namespace UltraCanvas {
namespace TrayIconBackend {

namespace {

    constexpr const char* kItemPath = "/StatusNotifierItem";
    constexpr const char* kMenuPath = "/MenuBar";
    constexpr const char* kWatcherName = "org.kde.StatusNotifierWatcher";
    constexpr const char* kWatcherPath = "/StatusNotifierWatcher";
    constexpr const char* kItemInterface = "org.kde.StatusNotifierItem";
    constexpr const char* kMenuInterface = "com.canonical.dbusmenu";

    constexpr const char* kItemXml =
        "<node>"
        "  <interface name='org.kde.StatusNotifierItem'>"
        "    <property name='Category' type='s' access='read'/>"
        "    <property name='Id' type='s' access='read'/>"
        "    <property name='Title' type='s' access='read'/>"
        "    <property name='Status' type='s' access='read'/>"
        "    <property name='WindowId' type='i' access='read'/>"
        "    <property name='IconName' type='s' access='read'/>"
        "    <property name='IconPixmap' type='a(iiay)' access='read'/>"
        "    <property name='IconThemePath' type='s' access='read'/>"
        "    <property name='ToolTip' type='(sa(iiay)ss)' access='read'/>"
        "    <property name='ItemIsMenu' type='b' access='read'/>"
        "    <property name='Menu' type='o' access='read'/>"
        "    <method name='Activate'><arg type='i' direction='in'/><arg type='i' direction='in'/></method>"
        "    <method name='SecondaryActivate'><arg type='i' direction='in'/><arg type='i' direction='in'/></method>"
        "    <method name='ContextMenu'><arg type='i' direction='in'/><arg type='i' direction='in'/></method>"
        "    <method name='Scroll'><arg type='i' direction='in'/><arg type='s' direction='in'/></method>"
        "    <signal name='NewTitle'/>"
        "    <signal name='NewIcon'/>"
        "    <signal name='NewToolTip'/>"
        "    <signal name='NewStatus'><arg type='s'/></signal>"
        "  </interface>"
        "</node>";

    constexpr const char* kMenuXml =
        "<node>"
        "  <interface name='com.canonical.dbusmenu'>"
        "    <property name='Version' type='u' access='read'/>"
        "    <property name='TextDirection' type='s' access='read'/>"
        "    <property name='Status' type='s' access='read'/>"
        "    <property name='IconThemePath' type='as' access='read'/>"
        "    <method name='GetLayout'>"
        "      <arg type='i' direction='in'/><arg type='i' direction='in'/><arg type='as' direction='in'/>"
        "      <arg type='u' direction='out'/><arg type='(ia{sv}av)' direction='out'/>"
        "    </method>"
        "    <method name='GetGroupProperties'>"
        "      <arg type='ai' direction='in'/><arg type='as' direction='in'/>"
        "      <arg type='a(ia{sv})' direction='out'/>"
        "    </method>"
        "    <method name='GetProperty'>"
        "      <arg type='i' direction='in'/><arg type='s' direction='in'/><arg type='v' direction='out'/>"
        "    </method>"
        "    <method name='Event'>"
        "      <arg type='i' direction='in'/><arg type='s' direction='in'/><arg type='v' direction='in'/>"
        "      <arg type='u' direction='in'/>"
        "    </method>"
        "    <method name='EventGroup'>"
        "      <arg type='a(isvu)' direction='in'/><arg type='ai' direction='out'/>"
        "    </method>"
        "    <method name='AboutToShow'><arg type='i' direction='in'/><arg type='b' direction='out'/></method>"
        "    <method name='AboutToShowGroup'>"
        "      <arg type='ai' direction='in'/><arg type='ai' direction='out'/><arg type='ai' direction='out'/>"
        "    </method>"
        "    <signal name='LayoutUpdated'><arg type='u'/><arg type='i'/></signal>"
        "    <signal name='ItemsPropertiesUpdated'><arg type='a(ia{sv})'/><arg type='a(ias)'/></signal>"
        "  </interface>"
        "</node>";

    // One size of the picture: ARGB32, straight alpha, network byte order.
    struct Frame {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> argb;
    };

    std::vector<Frame> FramesOf(const std::string& iconFile) {
        std::vector<Frame> frames;
        if (iconFile.empty()) return frames;
        auto image = UCImageRaster::Load(iconFile, false);
        if (!image || !image->IsValid()) return frames;
        for (const int size : {16, 22, 24, 32, 48, 64}) {
            auto pixmap = image->GetPixmap(size, size);
            if (!pixmap || !pixmap->IsValid()) continue;
            const int width = pixmap->GetWidth();
            const int height = pixmap->GetHeight();
            const uint32_t* pixels = pixmap->GetPixelData();
            if (!pixels || width <= 0 || height <= 0) continue;
            Frame frame;
            frame.width = width;
            frame.height = height;
            frame.argb.reserve(static_cast<size_t>(width) * static_cast<size_t>(height) * 4);
            for (int i = 0; i < width * height; ++i) {
                // cairo's pixels are premultiplied; the protocol's are not.
                const uint32_t pixel = pixels[i];
                const uint32_t alpha = pixel >> 24;
                auto straight = [alpha](uint32_t channel) -> uint8_t {
                    if (alpha == 0) return 0;
                    const uint32_t value = (channel * 255 + alpha / 2) / alpha;
                    return static_cast<uint8_t>(value > 255 ? 255 : value);
                };
                frame.argb.push_back(static_cast<uint8_t>(alpha));
                frame.argb.push_back(straight((pixel >> 16) & 0xff));
                frame.argb.push_back(straight((pixel >> 8) & 0xff));
                frame.argb.push_back(straight(pixel & 0xff));
            }
            frames.push_back(std::move(frame));
        }
        return frames;
    }

    // A label as dbusmenu reads it: an underscore marks the next letter as
    // the mnemonic, so one meant as a character is doubled.
    std::string MenuLabel(const std::string& label) {
        std::string text;
        text.reserve(label.size());
        for (const char c : label) {
            text += c;
            if (c == '_') text += '_';
        }
        return text;
    }

    std::atomic<int> g_itemCounter{0};

} // namespace

struct Native {
    // Shared with the UI thread.
    std::mutex mutex;
    Description description;
    std::vector<Frame> frames;
    uint32_t revision = 1;
    bool iconDirty = false;
    bool tooltipDirty = false;
    bool menuDirty = false;
    EventCallback onEvent;
    std::atomic<bool> stop{false};
    GMainContext* context = nullptr;   // set before Create returns, cleared by the thread at its end
    std::thread worker;

    // The icon's thread's own.
    GDBusConnection* bus = nullptr;
    GDBusNodeInfo* itemInfo = nullptr;
    GDBusNodeInfo* menuInfo = nullptr;
    guint itemObject = 0;
    guint menuObject = 0;
    guint watcherSubscription = 0;
    std::string busName;
};

namespace {

    // ===== THE ITEM =====
    GVariant* PixmapsOf(Native* native) {
        GVariantBuilder frames;
        g_variant_builder_init(&frames, G_VARIANT_TYPE("a(iiay)"));
        std::lock_guard<std::mutex> lock(native->mutex);
        for (const Frame& frame : native->frames) {
            g_variant_builder_add(&frames, "(ii@ay)", frame.width, frame.height,
                                  g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, frame.argb.data(), frame.argb.size(), 1));
        }
        return g_variant_builder_end(&frames);
    }

    GVariant* OnItemProperty(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* property,
                             GError** error, gpointer data) {
        auto* native = static_cast<Native*>(data);
        const std::string name = property ? property : "";
        std::string id;
        std::string tooltip;
        {
            std::lock_guard<std::mutex> lock(native->mutex);
            id = native->description.id;
            tooltip = native->description.tooltip;
        }
        if (name == "Category") return g_variant_new_string("ApplicationStatus");
        if (name == "Id" || name == "Title") return g_variant_new_string(id.c_str());
        if (name == "Status") return g_variant_new_string("Active");
        if (name == "WindowId") return g_variant_new_int32(0);
        if (name == "IconName" || name == "IconThemePath") return g_variant_new_string("");
        if (name == "IconPixmap") return PixmapsOf(native);
        if (name == "ToolTip") {
            return g_variant_new("(s@a(iiay)ss)", "", g_variant_new_array(G_VARIANT_TYPE("(iiay)"), nullptr, 0),
                                 tooltip.c_str(), "");
        }
        if (name == "ItemIsMenu") return g_variant_new_boolean(FALSE);
        if (name == "Menu") return g_variant_new_object_path(kMenuPath);
        g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY, "No such property: %s", name.c_str());
        return nullptr;
    }

    void Report(Native* native, int menuIndex) {
        EventCallback callback;
        {
            std::lock_guard<std::mutex> lock(native->mutex);
            callback = native->onEvent;
        }
        if (callback && !native->stop.load()) callback(menuIndex);
    }

    void OnItemMethod(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* method, GVariant*,
                      GDBusMethodInvocation* invocation, gpointer data) {
        auto* native = static_cast<Native*>(data);
        const std::string name = method ? method : "";
        // A click; the middle button, the wheel and a host that wants the
        // program to draw the menu itself have nothing to do here.
        if (name == "Activate") Report(native, -1);
        g_dbus_method_invocation_return_value(invocation, nullptr);
    }

    // ===== THE MENU =====
    GVariant* EntryProperties(const MenuLine& line) {
        GVariantBuilder properties;
        g_variant_builder_init(&properties, G_VARIANT_TYPE("a{sv}"));
        if (line.separator) {
            g_variant_builder_add(&properties, "{sv}", "type", g_variant_new_string("separator"));
        } else {
            g_variant_builder_add(&properties, "{sv}", "label", g_variant_new_string(MenuLabel(line.label).c_str()));
            g_variant_builder_add(&properties, "{sv}", "enabled", g_variant_new_boolean(line.enabled));
            if (line.checkable) {
                g_variant_builder_add(&properties, "{sv}", "toggle-type", g_variant_new_string("checkmark"));
                g_variant_builder_add(&properties, "{sv}", "toggle-state", g_variant_new_int32(line.checked ? 1 : 0));
            }
        }
        g_variant_builder_add(&properties, "{sv}", "visible", g_variant_new_boolean(TRUE));
        return g_variant_builder_end(&properties);
    }

    GVariant* RootProperties() {
        GVariantBuilder properties;
        g_variant_builder_init(&properties, G_VARIANT_TYPE("a{sv}"));
        g_variant_builder_add(&properties, "{sv}", "children-display", g_variant_new_string("submenu"));
        return g_variant_builder_end(&properties);
    }

    GVariant* EmptyChildren() {
        return g_variant_new_array(G_VARIANT_TYPE_VARIANT, nullptr, 0);
    }

    // The entries are numbered from 1 in the order of the menu; 0 is the root.
    GVariant* LayoutOf(const std::vector<MenuLine>& menu, int32_t parentId) {
        if (parentId > 0 && static_cast<size_t>(parentId) <= menu.size()) {
            return g_variant_new("(i@a{sv}@av)", parentId, EntryProperties(menu[static_cast<size_t>(parentId) - 1]),
                                 EmptyChildren());
        }
        GVariantBuilder children;
        g_variant_builder_init(&children, G_VARIANT_TYPE("av"));
        for (size_t i = 0; i < menu.size(); ++i) {
            g_variant_builder_add(&children, "v",
                                  g_variant_new("(i@a{sv}@av)", static_cast<int32_t>(i + 1), EntryProperties(menu[i]),
                                                EmptyChildren()));
        }
        return g_variant_new("(i@a{sv}av)", 0, RootProperties(), &children);
    }

    void HandleMenuEvent(Native* native, int32_t entryId, const char* eventId) {
        if (!eventId || std::string(eventId) != "clicked" || entryId < 1) return;
        size_t count = 0;
        {
            std::lock_guard<std::mutex> lock(native->mutex);
            count = native->description.menu.size();
        }
        if (static_cast<size_t>(entryId) <= count) Report(native, entryId - 1);
    }

    void OnMenuMethod(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* method,
                      GVariant* parameters, GDBusMethodInvocation* invocation, gpointer data) {
        auto* native = static_cast<Native*>(data);
        const std::string name = method ? method : "";
        std::vector<MenuLine> menu;
        uint32_t revision = 0;
        {
            std::lock_guard<std::mutex> lock(native->mutex);
            menu = native->description.menu;
            revision = native->revision;
        }
        if (name == "GetLayout") {
            gint32 parentId = 0;
            gint32 depth = 0;
            GVariant* names = nullptr;
            g_variant_get(parameters, "(ii@as)", &parentId, &depth, &names);
            if (names) g_variant_unref(names);
            g_dbus_method_invocation_return_value(invocation,
                                                  g_variant_new("(u@(ia{sv}av))", revision, LayoutOf(menu, parentId)));
        } else if (name == "GetGroupProperties") {
            GVariantIter* ids = nullptr;
            GVariant* names = nullptr;
            g_variant_get(parameters, "(ai@as)", &ids, &names);
            if (names) g_variant_unref(names);
            std::vector<int32_t> wanted;
            gint32 id = 0;
            while (ids && g_variant_iter_next(ids, "i", &id)) wanted.push_back(id);
            if (ids) g_variant_iter_free(ids);
            if (wanted.empty()) {
                for (size_t i = 0; i <= menu.size(); ++i) wanted.push_back(static_cast<int32_t>(i));
            }
            GVariantBuilder result;
            g_variant_builder_init(&result, G_VARIANT_TYPE("a(ia{sv})"));
            for (const int32_t entryId : wanted) {
                if (entryId == 0) {
                    g_variant_builder_add(&result, "(i@a{sv})", 0, RootProperties());
                } else if (entryId > 0 && static_cast<size_t>(entryId) <= menu.size()) {
                    g_variant_builder_add(&result, "(i@a{sv})", entryId,
                                          EntryProperties(menu[static_cast<size_t>(entryId) - 1]));
                }
            }
            g_dbus_method_invocation_return_value(invocation, g_variant_new("(a(ia{sv}))", &result));
        } else if (name == "GetProperty") {
            gint32 entryId = 0;
            const gchar* property = nullptr;
            g_variant_get(parameters, "(i&s)", &entryId, &property);
            GVariant* properties = entryId == 0 ? RootProperties()
                                   : (entryId > 0 && static_cast<size_t>(entryId) <= menu.size())
                                       ? EntryProperties(menu[static_cast<size_t>(entryId) - 1])
                                       : nullptr;
            GVariant* value = properties ? g_variant_lookup_value(properties, property ? property : "", nullptr) : nullptr;
            if (properties) g_variant_unref(g_variant_ref_sink(properties));
            if (value) {
                g_dbus_method_invocation_return_value(invocation, g_variant_new("(v)", value));
                g_variant_unref(value);
            } else {
                g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR, G_DBUS_ERROR_INVALID_ARGS,
                                                      "No such entry or property");
            }
        } else if (name == "Event") {
            gint32 entryId = 0;
            const gchar* eventId = nullptr;
            GVariant* value = nullptr;
            guint32 timestamp = 0;
            g_variant_get(parameters, "(i&svu)", &entryId, &eventId, &value, &timestamp);
            if (value) g_variant_unref(value);
            // Answered first: the callback may take its time on the UI thread.
            std::string event = eventId ? eventId : "";
            g_dbus_method_invocation_return_value(invocation, nullptr);
            HandleMenuEvent(native, entryId, event.c_str());
        } else if (name == "EventGroup") {
            GVariantIter* events = nullptr;
            g_variant_get(parameters, "(a(isvu))", &events);
            std::vector<std::pair<int32_t, std::string>> received;
            gint32 entryId = 0;
            const gchar* eventId = nullptr;
            GVariant* value = nullptr;
            guint32 timestamp = 0;
            GVariantBuilder unknown;
            g_variant_builder_init(&unknown, G_VARIANT_TYPE("ai"));
            while (events && g_variant_iter_next(events, "(i&svu)", &entryId, &eventId, &value, &timestamp)) {
                if (value) g_variant_unref(value);
                if (entryId < 0 || static_cast<size_t>(entryId) > menu.size()) {
                    g_variant_builder_add(&unknown, "i", entryId);
                } else {
                    received.emplace_back(entryId, eventId ? eventId : "");
                }
            }
            if (events) g_variant_iter_free(events);
            g_dbus_method_invocation_return_value(invocation, g_variant_new("(ai)", &unknown));
            for (const auto& [id, event] : received) HandleMenuEvent(native, id, event.c_str());
        } else if (name == "AboutToShow") {
            g_dbus_method_invocation_return_value(invocation, g_variant_new("(b)", FALSE));
        } else if (name == "AboutToShowGroup") {
            g_dbus_method_invocation_return_value(
                invocation, g_variant_new("(@ai@ai)", g_variant_new_array(G_VARIANT_TYPE_INT32, nullptr, 0),
                                          g_variant_new_array(G_VARIANT_TYPE_INT32, nullptr, 0)));
        } else {
            g_dbus_method_invocation_return_error(invocation, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_METHOD,
                                                  "No such method: %s", name.c_str());
        }
    }

    GVariant* OnMenuProperty(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar* property,
                             GError** error, gpointer) {
        const std::string name = property ? property : "";
        if (name == "Version") return g_variant_new_uint32(3);
        if (name == "TextDirection") return g_variant_new_string("ltr");
        if (name == "Status") return g_variant_new_string("normal");
        if (name == "IconThemePath") return g_variant_new_strv(nullptr, 0);
        g_set_error(error, G_DBUS_ERROR, G_DBUS_ERROR_UNKNOWN_PROPERTY, "No such property: %s", name.c_str());
        return nullptr;
    }

    const GDBusInterfaceVTable kItemVTable = {OnItemMethod, OnItemProperty, nullptr, {nullptr}};
    const GDBusInterfaceVTable kMenuVTable = {OnMenuMethod, OnMenuProperty, nullptr, {nullptr}};

    // ===== THE WATCHER =====
    bool RegisterWithWatcher(Native* native, std::string& error) {
        GError* gerror = nullptr;
        GVariant* reply = g_dbus_connection_call_sync(
            native->bus, kWatcherName, kWatcherPath, kWatcherName, "RegisterStatusNotifierItem",
            g_variant_new("(s)", native->busName.c_str()), nullptr, G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, nullptr,
            &gerror);
        if (reply) {
            g_variant_unref(reply);
            return true;
        }
        if (gerror && (g_error_matches(gerror, G_DBUS_ERROR, G_DBUS_ERROR_SERVICE_UNKNOWN) ||
                       g_error_matches(gerror, G_DBUS_ERROR, G_DBUS_ERROR_NAME_HAS_NO_OWNER))) {
            error = "No notification area runs on this desktop (nothing owns org.kde.StatusNotifierWatcher on "
                    "the session bus; on GNOME the AppIndicator extension provides one).";
        } else {
            error = std::string("The notification area did not take the icon: ") +
                    (gerror ? gerror->message : "unknown error");
        }
        if (gerror) g_error_free(gerror);
        return false;
    }

    // A watcher that appears - a desktop starting, or starting again -
    // knows nothing of the icon yet.
    void OnWatcherOwnerChanged(GDBusConnection*, const gchar*, const gchar*, const gchar*, const gchar*,
                               GVariant* parameters, gpointer data) {
        auto* native = static_cast<Native*>(data);
        const gchar* name = nullptr;
        const gchar* oldOwner = nullptr;
        const gchar* newOwner = nullptr;
        g_variant_get(parameters, "(&s&s&s)", &name, &oldOwner, &newOwner);
        if (!newOwner || !*newOwner) return;
        g_dbus_connection_call(native->bus, kWatcherName, kWatcherPath, kWatcherName, "RegisterStatusNotifierItem",
                               g_variant_new("(s)", native->busName.c_str()), nullptr,
                               G_DBUS_CALL_FLAGS_NO_AUTO_START, 3000, nullptr, nullptr, nullptr);
    }

    // ===== CHANGES FROM THE UI THREAD =====
    gboolean AnnounceChanges(gpointer data) {
        auto* native = static_cast<Native*>(data);
        bool icon = false;
        bool tooltip = false;
        bool menu = false;
        uint32_t revision = 0;
        {
            std::lock_guard<std::mutex> lock(native->mutex);
            std::swap(icon, native->iconDirty);
            std::swap(tooltip, native->tooltipDirty);
            std::swap(menu, native->menuDirty);
            revision = native->revision;
        }
        if (!native->bus) return G_SOURCE_REMOVE;
        if (icon) g_dbus_connection_emit_signal(native->bus, nullptr, kItemPath, kItemInterface, "NewIcon", nullptr, nullptr);
        if (tooltip) {
            g_dbus_connection_emit_signal(native->bus, nullptr, kItemPath, kItemInterface, "NewToolTip", nullptr, nullptr);
        }
        if (menu) {
            g_dbus_connection_emit_signal(native->bus, nullptr, kMenuPath, kMenuInterface, "LayoutUpdated",
                                          g_variant_new("(ui)", revision, 0), nullptr);
        }
        return G_SOURCE_REMOVE;
    }

    // ===== THE THREAD =====
    void TakeDown(Native* native) {
        if (native->bus) {
            if (native->watcherSubscription) g_dbus_connection_signal_unsubscribe(native->bus, native->watcherSubscription);
            if (native->itemObject) g_dbus_connection_unregister_object(native->bus, native->itemObject);
            if (native->menuObject) g_dbus_connection_unregister_object(native->bus, native->menuObject);
            // A private connection: closing it drops the name, and the
            // watcher drops the icon.
            g_dbus_connection_close_sync(native->bus, nullptr, nullptr);
            g_object_unref(native->bus);
            native->bus = nullptr;
        }
        native->watcherSubscription = 0;
        native->itemObject = 0;
        native->menuObject = 0;
        if (native->itemInfo) g_dbus_node_info_unref(native->itemInfo);
        if (native->menuInfo) g_dbus_node_info_unref(native->menuInfo);
        native->itemInfo = nullptr;
        native->menuInfo = nullptr;
    }

    bool SetUp(Native* native, std::string& error) {
        GError* gerror = nullptr;
        gchar* address = g_dbus_address_get_for_bus_sync(G_BUS_TYPE_SESSION, nullptr, &gerror);
        if (address) {
            native->bus = g_dbus_connection_new_for_address_sync(
                address,
                static_cast<GDBusConnectionFlags>(G_DBUS_CONNECTION_FLAGS_AUTHENTICATION_CLIENT |
                                                  G_DBUS_CONNECTION_FLAGS_MESSAGE_BUS_CONNECTION),
                nullptr, nullptr, &gerror);
            g_free(address);
        }
        if (!native->bus) {
            error = std::string("The D-Bus session bus, which the notification area is reached over, cannot be "
                                "reached: ") +
                    (gerror ? gerror->message : "unknown error");
            if (gerror) g_error_free(gerror);
            return false;
        }
        g_dbus_connection_set_exit_on_close(native->bus, FALSE);

        native->itemInfo = g_dbus_node_info_new_for_xml(kItemXml, nullptr);
        native->menuInfo = g_dbus_node_info_new_for_xml(kMenuXml, nullptr);
        if (native->itemInfo && native->menuInfo) {
            native->itemObject = g_dbus_connection_register_object(native->bus, kItemPath, native->itemInfo->interfaces[0],
                                                                   &kItemVTable, native, nullptr, nullptr);
            native->menuObject = g_dbus_connection_register_object(native->bus, kMenuPath, native->menuInfo->interfaces[0],
                                                                   &kMenuVTable, native, nullptr, nullptr);
        }
        if (!native->itemObject || !native->menuObject) {
            error = "The tray icon could not be exported on the session bus.";
            return false;
        }

        native->busName = "org.kde.StatusNotifierItem-" + std::to_string(getpid()) + "-" +
                          std::to_string(++g_itemCounter);
        GVariant* owned = g_dbus_connection_call_sync(
            native->bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName",
            g_variant_new("(su)", native->busName.c_str(), 4u /* DBUS_NAME_FLAG_DO_NOT_QUEUE */), G_VARIANT_TYPE("(u)"),
            G_DBUS_CALL_FLAGS_NONE, 3000, nullptr, &gerror);
        guint32 result = 0;
        if (owned) {
            g_variant_get(owned, "(u)", &result);
            g_variant_unref(owned);
        }
        if (result != 1 /* DBUS_REQUEST_NAME_REPLY_PRIMARY_OWNER */) {
            error = "The tray icon's bus name " + native->busName + " could not be taken" +
                    (gerror ? std::string(": ") + gerror->message : std::string("."));
            if (gerror) g_error_free(gerror);
            return false;
        }

        native->watcherSubscription = g_dbus_connection_signal_subscribe(
            native->bus, "org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged", "/org/freedesktop/DBus",
            kWatcherName, G_DBUS_SIGNAL_FLAGS_NONE, OnWatcherOwnerChanged, native, nullptr);
        return RegisterWithWatcher(native, error);
    }

    void Run(Native* native, std::promise<std::string>* ready) {
        GMainContext* context = g_main_context_new();
        g_main_context_push_thread_default(context);
        std::string error;
        const bool ok = SetUp(native, error);
        if (ok) {
            native->context = context;
            ready->set_value("");
            while (!native->stop.load()) g_main_context_iteration(context, TRUE);
        }
        TakeDown(native);
        // What the take-down left queued (the replies of the closing calls).
        for (int i = 0; i < 100 && g_main_context_iteration(context, FALSE); ++i) {
        }
        g_main_context_pop_thread_default(context);
        if (!ok) {
            g_main_context_unref(context);
            ready->set_value(error.empty() ? "The tray icon could not be shown." : error);
        }
        // Shown, the context is kept until Destroy has woken this thread for
        // the last time, and unreferenced there.
    }

} // namespace

Native* Create(const Description& description, EventCallback onEvent, std::string& error) {
    auto* native = new Native();
    native->description = description;
    native->frames = FramesOf(description.iconFile);
    native->onEvent = std::move(onEvent);
    std::promise<std::string> ready;
    std::future<std::string> answer = ready.get_future();
    native->worker = std::thread(Run, native, &ready);
    error = answer.get();
    if (!error.empty()) {
        native->worker.join();
        delete native;
        return nullptr;
    }
    return native;
}

void Update(Native* native, const Description& description, bool iconChanged) {
    if (!native) return;
    std::vector<Frame> frames;
    if (iconChanged) frames = FramesOf(description.iconFile);   // read here, not on the bus's thread
    {
        std::lock_guard<std::mutex> lock(native->mutex);
        if (iconChanged) {
            native->frames = std::move(frames);
            native->iconDirty = true;
        }
        if (native->description.tooltip != description.tooltip || native->description.id != description.id) {
            native->tooltipDirty = true;
        }
        bool menuChanged = native->description.menu.size() != description.menu.size();
        for (size_t i = 0; !menuChanged && i < description.menu.size(); ++i) {
            const MenuLine& a = native->description.menu[i];
            const MenuLine& b = description.menu[i];
            menuChanged = a.label != b.label || a.enabled != b.enabled || a.checkable != b.checkable ||
                          a.checked != b.checked || a.separator != b.separator;
        }
        if (menuChanged) {
            ++native->revision;
            native->menuDirty = true;
        }
        native->description = description;
    }
    if (native->context) g_main_context_invoke_full(native->context, G_PRIORITY_DEFAULT, AnnounceChanges, native, nullptr);
}

void Destroy(Native* native) {
    if (!native) return;
    {
        std::lock_guard<std::mutex> lock(native->mutex);
        native->onEvent = nullptr;
    }
    native->stop.store(true);
    if (native->context) g_main_context_wakeup(native->context);
    if (native->worker.joinable()) native->worker.join();
    if (native->context) g_main_context_unref(native->context);
    delete native;
}

bool Available(std::string& reason) {
    GError* gerror = nullptr;
    GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &gerror);
    if (!bus) {
        reason = std::string("The D-Bus session bus cannot be reached: ") + (gerror ? gerror->message : "unknown error");
        if (gerror) g_error_free(gerror);
        return false;
    }
    GVariant* reply = g_dbus_connection_call_sync(bus, "org.freedesktop.DBus", "/org/freedesktop/DBus",
                                                  "org.freedesktop.DBus", "NameHasOwner",
                                                  g_variant_new("(s)", kWatcherName), G_VARIANT_TYPE("(b)"),
                                                  G_DBUS_CALL_FLAGS_NONE, 3000, nullptr, nullptr);
    gboolean owned = FALSE;
    if (reply) {
        g_variant_get(reply, "(b)", &owned);
        g_variant_unref(reply);
    }
    g_object_unref(bus);
    if (!owned) {
        reason = "No notification area runs on this desktop (nothing owns org.kde.StatusNotifierWatcher on the "
                 "session bus; on GNOME the AppIndicator extension provides one).";
        return false;
    }
    reason.clear();
    return true;
}

} // namespace TrayIconBackend
} // namespace UltraCanvas
