// Apps/UltraDesktop/ui/UltraDesktopTaskbarDrops.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDesktopTaskbarDrops.h"

#include "UltraCanvasFileDragIcon.h"

#include <utility>

using namespace UltraCanvas;

namespace UltraDesktop {

void UltraDesktopTaskbarDrops::Add(const std::shared_ptr<UltraCanvasButton>& button, Target target) {
    if (!button) return;
    // The buttons of a bar that was built anew are gone.
    for (auto it = targets_.begin(); it != targets_.end();) {
        it = it->second.button.expired() ? targets_.erase(it) : std::next(it);
    }
    targets_[button.get()] = Entry{button, std::move(target)};
}

void UltraDesktopTaskbarDrops::Watch(UltraCanvasWindowBase* window) {
    if (!window) return;
    for (auto it = watched_.begin(); it != watched_.end();) {
        const auto known = it->lock();
        if (known.get() == window) return;
        it = known ? std::next(it) : watched_.erase(it);
    }
    watched_.push_back(window->GetWindowWeakPtr());
    window->InstallEventFilter("taskbar-drops", [this](const UCEvent& event) { return OnDrag(event); },
                               {UCEventType::DragOver, UCEventType::DragLeave, UCEventType::Drop});
}

void UltraDesktopTaskbarDrops::Light(const std::shared_ptr<UltraCanvasButton>& button) {
    const auto before = lit_.lock();
    if (before == button) return;
    if (before) before->SetHovered(false);
    if (button) button->SetHovered(true);
    lit_ = button;
}

bool UltraDesktopTaskbarDrops::OnDrag(const UCEvent& event) {
    // DragEnter is not looked at: on X11 it comes before the drag has told
    // where it is, and the first DragOver follows at once.
    const auto found = event.type == UCEventType::DragLeave ? targets_.end() : targets_.find(event.targetElement);
    const auto button = found == targets_.end() ? nullptr : found->second.button.lock();
    if (!button || event.dragMimeType == UltraCanvasFileDragIcon::kDragMimeType) {
        over_ = nullptr;
        Light(nullptr);
        return false;
    }
    if (event.type == UCEventType::DragOver) {
        if (over_ != button.get()) {
            over_ = button.get();
            Light(found->second.target.takesFiles() ? button : nullptr);
        }
        return true;
    }
    over_ = nullptr;
    Light(nullptr);
    if (event.droppedFiles.empty()) return false;
    // A copy: what it opens may build the bars anew.
    const auto open = found->second.target.open;
    open(event.droppedFiles);
    return true;
}

} // namespace UltraDesktop
