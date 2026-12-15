// Apps/DeviceExplorer/ui/DeviceExplorerPanel.h
// DeviceExplorer's user interface as one container, so the application's
// window and the UltraCanvas demo's IODeviceManager page show the same code:
// the devices IODeviceManager has found on this machine as a tree on the left - the computer at the root, one branch per
// group (category, connection or backend, as the toolbar chooses), a row per
// device - and everything known about the selected row on the right, in
// titled sections. While a scan runs, a sliding bar under the tree says so.
//
// Nothing is painted by hand: an UltraCanvasTreeView for the tree, an
// UltraCanvasColumnsTreeView with section bars for the details, both in an
// UltraCanvasSplitPane, an UltraCanvasBusyIndicator (Bar) under the tree while
// a scan runs, and a toolbar of framework elements above them.
//
// A scan enumerates every backend, and SANE or CUPS can take seconds to
// answer, so it runs on a worker thread and parks its result in one slot a
// UI timer applies - the shape UltraNetMonitor and UltraCleaner use. Hot-plug
// changes arrive from IODeviceManager's watcher thread as a flag; the same
// timer re-reads the registry, which the manager has already re-enumerated.
//
// Selecting a printer asks it for its status and supplies, which takes an
// open session: a second worker opens the printer (if it is not open
// already), reads, closes it again, and parks the report the same way. One
// query runs at a time; a selection made meanwhile waits in one slot, so
// clicking through ten printers asks the last one, not all ten.
// Version: 0.4.0 - AddToolbarElement: the host puts a control of its own into the toolbar
//                  (DeviceExplorer's window: the Theme button)
// Version: 0.3.0 - the window's contents are a container of their own
//                  (DeviceExplorerWindow hosts it); the toolbar wraps and
//                  every label sizes to its text
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "DeviceExplorerModel.h"
#include "DeviceExplorerPrinterQuery.h"

#include "UltraCanvasBusyIndicator.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasColumnsTreeView.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasSplitPane.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasTreeView.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace DeviceExplorer {

// The whole DeviceExplorer user interface: a title row, the toolbar and the
// tree / details split, as a flex column that fills whatever box it is given.
// It owns the scan and printer-status threads and the UI timer; the
// destructor stops them, so dropping the panel (closing the window, leaving
// the demo page) is all its host does.
class DeviceExplorerPanel : public UltraCanvas::UltraCanvasContainer {
public:
    // `machine` describes the computer node; `grouping` is the initial
    // choice (--group on the command line); `version` is named in About.
    DeviceExplorerPanel(const std::string& identifier, const MachineSummary& machine,
                        DeviceGrouping grouping, std::string version);
    ~DeviceExplorerPanel() override;

    // Listens for hot-plug changes, starts the first scan and the UI timer.
    // Call once, after the panel is in a window.
    void Start();

    // A control of the host's own, placed in the toolbar after About -
    // DeviceExplorer's window puts its Theme button there; the demo page,
    // which is not the application, adds nothing.
    void AddToolbarElement(const std::shared_ptr<UltraCanvas::UltraCanvasUIElement>& element);

    // The description of this computer for the root node: only the System
    // category is probed (a few file reads), not every bus.
    static MachineSummary DescribeThisMachine();

private:
    // ===== CONSTRUCTION =====
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildToolbar();
    std::shared_ptr<UltraCanvas::UltraCanvasTreeView> BuildDeviceTree();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildScanRow();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildDetailsPane();

    // ===== DATA FLOW =====
    void StartScan();                   // UI thread; no-op while one runs
    void JoinScan();
    void OnTimer();                     // UI thread
    void ApplyInventory(DeviceInventory inventory);
    void ShowScanning(bool scanning);   // the bar under the tree

    // ===== PRINTER STATUS =====
    void RequestPrinterStatus(const std::string& deviceId);   // UI thread
    void JoinStatusQuery();
    void ApplyPendingPrinterStatus();                          // UI thread, from the timer

    // ===== TREE =====
    void RebuildTree();
    void ShowDetailsFor(const std::string& nodeId);
    void ShowSections(const std::string& title, const std::string& subtitle,
                      const std::vector<PropertySection>& sections);
    std::string IconFor(const DeviceGroup& group) const;
    std::string IconFor(const UltraCanvas::IODeviceInfo& info) const;
    void RefreshStatus();
    void ShowAbout();

    // ===== WIDGETS =====
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> subtitleLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> groupingDropdown_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> filterInput_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> rescanButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> expandButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> collapseButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> aboutButton_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> hostTools_;   // AddToolbarElement's row
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> statusLabel_;
    std::shared_ptr<UltraCanvas::UltraCanvasSplitPane> split_;
    std::shared_ptr<UltraCanvas::UltraCanvasTreeView> deviceTree_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> scanRow_;
    std::shared_ptr<UltraCanvas::UltraCanvasBusyIndicator> scanBar_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> detailTitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> detailSubtitle_;
    std::shared_ptr<UltraCanvas::UltraCanvasColumnsTreeView> detailView_;

    // ===== STATE (UI thread) =====
    MachineSummary machine_;
    std::string version_;
    bool started_ = false;
    DeviceGrouping grouping_ = DeviceGrouping::Category;
    std::string filter_;
    DeviceInventory inventory_;
    std::vector<DeviceGroup> groups_;           // pointers into inventory_
    std::string selectedNodeId_;
    std::set<std::string> collapsedGroups_;     // by group key, survives rebuilds
    bool rebuilding_ = false;                   // ignore selection echoes
    bool monitoring_ = false;
    std::string iconsDir_;
    UltraCanvas::TimerId uiTimer_ = 0;

    // ===== WORKER =====
    std::thread scanThread_;
    std::atomic<bool> scanning_{false};
    std::mutex pendingMutex_;
    std::optional<DeviceInventory> pending_;    // guarded by pendingMutex_
    std::atomic<bool> hotplugChanged_{false};   // set on the watcher's thread

    // ===== PRINTER STATUS WORKER =====
    std::thread statusThread_;
    std::atomic<bool> statusBusy_{false};
    std::mutex statusMutex_;
    std::optional<std::pair<std::string, PrinterStatusReport>> statusPending_;  // guarded
    std::string statusQueuedId_;                // UI thread: asked while busy
    std::string statusRunningId_;               // UI thread: being asked now
    PrinterStatusMap statusCache_;              // UI thread, by device id
};

} // namespace DeviceExplorer
