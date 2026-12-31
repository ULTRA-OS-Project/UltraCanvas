// Apps/DemoApp/UltraCanvasDemo.h
// Comprehensive demonstration program showing all UltraCanvas display elements
// Version: 1.0.19 - InfoWindow::Initialize takes the window's size (the layout audit asks for a phone's)
// Version: 1.0.18 - CreateTranslationExamples, and what the page keeps while the demo runs
// Version: 1.0.17 - CreateSpellCheckerExamples
// Version: 1.0.16 - CreateSpiralChartExamples
// Version: 1.0.15 - pageRebuildPending: the page shown is rebuilt on a theme switch
// Version: 1.0.14 - the header and the legend follow the theme (OnThemeChanged)
// Version: 1.0.13 - CreateRidgelineChartExamples
// Version: 1.0.12 - CreateThemeExamples (Modules > Theme)
// Version: 1.0.11 - CreateHistogramChartExamples
// Version: 1.0.10 - AddControlChartCard (the Line Chart page's control chart)
// Version: 1.0.9 - CreateTernaryChartExamples
// Version: 1.0.8 - treeFilterInput: a filter field over the component tree,
//                 with a "Reset" button inside it (OnTreeFilterChanged)
// Version: 1.0.7 - CreateListViewDashboardExamples is gone: the domain dashboard
//                 is the last section of CreateListViewExamples' page
// Version: 1.0.6 - DemoIconPath, SetFlatButtonIcon: flat icons instead of glyphs
// Version: 1.0.5 - Run(showInfoWindow): the About window can be left out at start
// Version: 1.0.4 - CreateListViewDashboardExamples: the domain dashboard, ported to
//                 the list view
// Version: 1.0.3 - CreateDomainTableDemo is gone with UltraCanvasTableDemo.cpp, which
//                 was in no build
// Version: 1.0.2
// Last Modified: 2026-12-31
// Author: UltraCanvas Framework
//
// One rule that every example file here follows, because the demo is the
// framework's worked example and gets copied outwards:
//
//   A callback stored on a widget must not capture a std::shared_ptr to that
//   widget, or to any container above it. The widget owns the callback, so
//   the callback owning the widget back closes a cycle neither end escapes -
//   the refcount never reaches zero and the whole subtree leaks. Capture the
//   back-reference raw instead:
//
//       button->onClick = [button = button.get(), status]() { ... };
//
//   which is valid for exactly as long as the callback can run, because the
//   thing holding the callback is the thing being pointed at. Captures that
//   point the other way are ownership and stay shared_ptr: a popup the
//   lambda keeps alive, a sibling it updates, the make_shared state it
//   counts in.
//
// And one about what goes into a label or a button's text: only characters
// the bundled UI font has. An emoji, a check mark, an arrow or a "▼" drawn as
// text depends on some other font having it, and where none does - Windows,
// with the bundled fonts - it shows as a box of hex digits. Give a button a
// flat icon instead (SetFlatButtonIcon, media/icons/menu/), and write
// "Raster to SVG" rather than "Raster → SVG".
#pragma once

#include "UltraCanvasWindow.h"
#include "UltraCanvasTreeView.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasMenu.h"
#include "UltraCanvasSlider.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasTabbedContainer.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasApplication.h"
#include "UltraCanvasConfig.h"
#include "UltraCanvasUtils.h"
#include "UltraLocalisation/UltraLocalisation.h"   // Tr for the shell's texts
#include "Plugins/Diagrams/UltraCanvasNodeDiagram.h"
#include "Plugins/Diagrams/UltraCanvasGourceTree.h"
#include <memory>
#include <map>
#include <functional>

namespace UltraCanvas {

    class DemoTranslation;

// ===== DEMO COMPONENT CATEGORIES =====
    enum class DemoCategory {
        BasicUI,
        ExtendedFunctionality,
        BitmapElements,
        VectorElements,
        Diagrams,
        Charts,
        InfoGraphics,
        Graphics3D,
        VideoElements,
        TextDocuments,
        AudioElements,
        Tools,
        Widgets,
        Modules,
        Dependencies
    };

// ===== IMPLEMENTATION STATUS =====
    enum class ImplementationStatus {
        FullyImplemented,    // Green checkmark icon
        PartiallyImplemented, // Yellow warning icon
        NotImplemented,      // Red X icon
        Planned             // Blue info icon
    };

    // ===== INFO WINDOW CLASS =====
    class InfoWindow : public UltraCanvasWindow {
    private:
        std::shared_ptr<UltraCanvasLabel> titleLabel;
        std::shared_ptr<UltraCanvasLabel> infoLabel1;
        std::shared_ptr<UltraCanvasLabel> infoLabel1_1;
        std::shared_ptr<UltraCanvasLabel> infoLabel1_2;
        std::shared_ptr<UltraCanvasLabel> infoLabel1_3;
        std::shared_ptr<UltraCanvasLabel> infoLabel1_4;
        std::shared_ptr<UltraCanvasLabel> infoLabel2;
        std::shared_ptr<UltraCanvasLabel> infoLabel3;
        std::shared_ptr<UltraCanvasImageElement> programmersGuideIcon;
        std::shared_ptr<UltraCanvasImageElement> exampleCodeIcon;
        std::shared_ptr<UltraCanvasButton> okButton;
        std::function<void()> onOkCallback;

    public:
        InfoWindow();
        ~InfoWindow();

        // The size is what a desktop gives it; a phone gives it the screen.
        // The layout audit asks for a phone's sizes.
        bool Initialize(UltraCanvasWindowBase* parent = nullptr, int width = 630, int height = 625);
        void SetOkCallback(std::function<void()> callback);

    private:
        void OnOkButtonClick();
        void CreateInfoContent();
    };

// ===== DEMO ITEM STRUCTURE =====
    struct DemoItem {
        std::string id;
        std::string displayName;
        std::string description;
        DemoCategory category;
        ImplementationStatus status;
        std::function<std::shared_ptr<UltraCanvasUIElement>()> createExample;
        std::vector<std::string> variants;

        std::string demoSource;  // File path for demo source code
        std::string demoDoc;      // File path for documentation

        DemoItem(const std::string& itemId, const std::string& name, const std::string& desc,
                 DemoCategory cat, ImplementationStatus stat)
                : id(itemId), displayName(name), description(desc), category(cat), status(stat) {}
    };

    // ===== LEGEND CONTAINER CLASS =====
    class DemoLegendContainer : public UltraCanvasContainer {
    private:
        std::shared_ptr<UltraCanvasLabel> legendTitle;
        std::shared_ptr<UltraCanvasImageElement> implementedIcon;
        std::shared_ptr<UltraCanvasLabel> implementedLabel;
        std::shared_ptr<UltraCanvasImageElement> partialIcon;
        std::shared_ptr<UltraCanvasLabel> partialLabel;
        std::shared_ptr<UltraCanvasImageElement> notImplementedIcon;
        std::shared_ptr<UltraCanvasLabel> notImplementedLabel;

    public:
        DemoLegendContainer(const std::string& identifier);
        void SetupLegend(const std::string& implementedIconPath,
                         const std::string& partialIconPath,
                         const std::string& notImplementedIconPath);
        // Light, as it was designed, or the theme's panel and inks
        void PaintThemeColours(const UltraCanvasTheme& theme);
        void OnThemeChanged(const UltraCanvasTheme& theme) override {
            UltraCanvasContainer::OnThemeChanged(theme);
            PaintThemeColours(theme);
        }

    };

    class DemoHeaderContainer : public UltraCanvasContainer {
    private:
        std::shared_ptr<UltraCanvasLabel> titleLabel;
        std::shared_ptr<UltraCanvasImageElement> sourceButton;
        std::shared_ptr<UltraCanvasImageElement> docButton;
        std::shared_ptr<UltraCanvasUIElement> dividerLine;
        std::shared_ptr<UltraCanvasWindow> sourceWindow;
        std::shared_ptr<UltraCanvasWindow> docWindow;
        std::string currentSourceFile;
        std::string currentDocFile;

    public:
        DemoHeaderContainer(const std::string& identifier);

        void SetDemoTitle(const std::string& title);
        void SetSourceFile(const std::string& sourceFile);
        void SetDocFile(const std::string& docFile);

        void ShowSourceWindow();
        void ShowDocumentationWindow();

        void PaintThemeColours(const UltraCanvasTheme& theme);
        void OnThemeChanged(const UltraCanvasTheme& theme) override {
            UltraCanvasContainer::OnThemeChanged(theme);
            PaintThemeColours(theme);
        }

    private:
        std::string LoadFileContent(const std::string& filePath);
        std::string GetFileExtension(const std::string& filePath);
        void CreateSourceWindow(const std::string& content, const std::string& title);
        void CreateDocumentationWindow(const std::string& content, const std::string& title);
    };
    // The control chart card the Line Chart page ends with
    // (UltraCanvasControlChartExamples.cpp).
    void AddControlChartCard(const std::shared_ptr<UltraCanvasContainer>& page);

// ===== MAIN DEMO APPLICATION CLASS =====
    class DemoCategoryBuilder;

    class UltraCanvasDemoApplication {
    friend DemoCategoryBuilder;
    private:
        // Core components
        std::shared_ptr<UltraCanvasWindow> mainWindow;
        std::shared_ptr<InfoWindow> infoWindow;
        std::shared_ptr<UltraCanvasTreeView> categoryTreeView;
        std::shared_ptr<UltraCanvasTextInput> treeFilterInput;   // filters categoryTreeView
        std::shared_ptr<UltraCanvasContainer> mainContainer;  // Main container for display area
        std::shared_ptr<DemoHeaderContainer> headerContainer;  // Header with title and buttons
        std::shared_ptr<UltraCanvasContainer> displayContainer;  // Content display area
        std::shared_ptr<DemoLegendContainer> legendContainer;  // Legend container for status icons
        std::shared_ptr<UltraCanvasLabel> descriptionLabel;

        // Demo items registry
        std::map<std::string, std::unique_ptr<DemoItem>> demoItems;
        std::map<DemoCategory, std::vector<std::string>> categoryItems;

        // Current display state
        std::string currentSelectedId;
        // A rebuild of the page shown is posted (a theme switch)
        bool pageRebuildPending = false;
        std::shared_ptr<UltraCanvasUIElement> currentDisplayElement;
        bool infoWindowShown = false;
        // Tools > Translation: the text, the translator and the downloads, which
        // go on while another page is open (UltraCanvasTranslationExamples.cpp)
        std::shared_ptr<DemoTranslation> translation;

    public:
        UltraCanvasDemoApplication();
        ~UltraCanvasDemoApplication();

        // ===== INITIALIZATION =====
        bool Initialize();
        void RegisterAllDemoItems();
        void SetupTreeView();
        void SetupLayout();
        void SetupLegendContainer();  // New method for legend setup

        // Info window
        void ShowInfoWindow();
        void CloseInfoWindow();

        // ===== DEMO ITEM MANAGEMENT =====
        void RegisterDemoItem(std::unique_ptr<DemoItem> item);
        void DisplayDemoItem(const std::string& itemId);
        // Show an item the way a click on the tree would: the display, the tree
        // selection and the header title move together.
        // Returns false for an unknown item id.
        bool SelectDemoItem(const std::string& itemId);
        // --audit-layout: open every page (or only `onlyPage`), lay it out and
        // list the text that does not fit and what a parent cuts off; with
        // pseudoLocalize every text first ~40% longer. 0: nothing found.
        int RunLayoutAudit(bool pseudoLocalize, const std::string& onlyPage);
        // Every text of the page on show ~40% longer, as a translation is
        // (--pseudo-loc with --component, to look at the result).
        void PseudoLocalizeCurrentPage();
        void ClearDisplay();
        void UpdateHeaderDisplay(const std::string& itemId);

        // ===== EVENT HANDLERS =====
        void OnTreeNodeSelected(TreeNode* node);
        // The filter field's text changed: narrow the tree to it (empty: the
        // whole tree again).
        void OnTreeFilterChanged(const std::string& text);
        void OnWindowResize(int newWidth, int newHeight);

        // ===== UTILITY METHODS =====
        std::string GetStatusIcon(ImplementationStatus status) const;
        std::string GetCategoryDisplayName(DemoCategory category) const;

        // ===== DEMO CREATION METHODS =====

        // Basic UI Elements
        std::shared_ptr<UltraCanvasUIElement> CreateButtonExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTextInputExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateDropdownExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateAutoCompleteExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateDatePickerExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTimePickerExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateAlertExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateNotificationToastExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePaginationExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateRatingExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateStepperExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateChipExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateChipGroupExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateCardExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateCollapsiblePanelExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateToolPanelStackExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSidebarNavigationExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMessageCenterExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateBadgeExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateBusyIndicatorExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSliderExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSpinnerExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateColorPickerExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateColorPaletteManagerExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateProfilePictureExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateScrollbarExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateLabelExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateCheckboxExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateToolbarExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTabExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSplitPaneExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateGroupBoxExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTooltipExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateBreadcrumbExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSlideshowExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateAlbumExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateFilerExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMediaViewerExamples();

        // Extended Functionality
        std::shared_ptr<UltraCanvasUIElement> CreateTreeViewExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTableViewExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSpreadsheetExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateListViewExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMenuExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMenuConfigExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSettingsPageKitExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateLocalisationEditorExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateDialogExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTextAreaExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSegmentedControlExamples();
        // Word-processing documents (.docx/.doc/.odt) in the WYSIWYG view, page by page
        std::shared_ptr<UltraCanvasUIElement> CreateODTExamples();
        // Presentations (.pptx/.ppt/.odp): the slide editor, the slide show, Save As
        std::shared_ptr<UltraCanvasUIElement> CreatePresentationExamples();

        // UltraNet integration demo
        std::shared_ptr<UltraCanvasUIElement> CreateNetworkingExamples();

        // Graphics Elements - BITMAP FORMATS
        std::shared_ptr<UltraCanvasUIElement> CreateBitmapNotImplementedExamples(const std::string& format);


        std::shared_ptr<UltraCanvasUIElement> Create3DExamples();
#ifdef ULTRACANVAS_ENABLE_GL
        std::shared_ptr<UltraCanvasUIElement> CreateGLSurfaceExamples();
#endif
        std::shared_ptr<UltraCanvasUIElement> CreateVideoExamples();

        // Document Elements
        std::shared_ptr<UltraCanvasUIElement> CreateTextDocumentExamples();
        // One vertical tab page showing a bundled sample file (media/textsamples)
        // rendered live by UltraCanvasTextArea's syntax renderer for `language`.
        std::shared_ptr<UltraCanvasUIElement> CreateTextSampleTabPage(const std::string& language,
                                                                      const std::string& filePath);
        // LaTeX demo page: scans media/LaTex for .tex files and presents each one
        // in a vertical tab (rendered output + source).
        std::shared_ptr<UltraCanvasUIElement> CreateLaTeXExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateEBookExamples();
        // WYSIWYG page: UltraCanvasRichTextEdit with toolbars built from real
        // elements and driven by GetFormatState(), plus .odt/.docx open & save.
        std::shared_ptr<UltraCanvasUIElement> CreateWYSIWYGExamples();
        // The same editor on Chinese, Arabic and Myanmar text: line breaking
        // without spaces, right-to-left paragraphs, complex-script shaping,
        // mixed-direction lines.
        std::shared_ptr<UltraCanvasUIElement> CreateWYSIWYGInternationalExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePartiallyImplementedExamples(const std::string& text);

        // Media Elements
        std::shared_ptr<UltraCanvasUIElement> CreateAudioExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateWaveformExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateVideoTimelineExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSpectrogramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateLevelMeterExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateAudioAnalysisExamples();

        // Data Visualization
        std::shared_ptr<UltraCanvasUIElement> CreateDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSankeyExamples();

        std::shared_ptr<UltraCanvasUIElement> CreateLineChartsExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateBarChartsExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateScatterPlotChartsExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateAreaChartsExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateFinancialChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePopulationChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePieChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSunburstChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateChordChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateCircularInfoGraphicExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateCircleDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateRadialBarChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateCircularProgressChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePolarChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateChartEngineExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateChartEngineComparisonExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateRadarChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateParallelCoordinateChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateHeatmapExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateContourChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePacketDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateGaugeExamples();

        std::shared_ptr<UltraCanvasUIElement> CreateContinentsPopulationExample();
        std::shared_ptr<UltraCanvasUIElement> CreateBrazilSchoolScoresExample();
        std::shared_ptr<UltraCanvasUIElement> CreateJitterPlotExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateBubbleChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateQuadrantChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateImportancePerformanceChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTernaryChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateHistogramChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateRidgelineChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSpiralChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateGanttChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateKanbanBoardExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateRaincloudPlotExample();
        std::shared_ptr<UltraCanvasUIElement> CreateScientificCrossMeansExample();
        std::shared_ptr<UltraCanvasUIElement> CreateBoxPlotOverlayExample();
        std::shared_ptr<UltraCanvasUIElement> CreateMarketCapitalizationExample();

        std::shared_ptr<UltraCanvasUIElement> CreateDivergingChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateDumbbellChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateFunnelChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePyramidChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateInfoGraphicsExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateWaterfallChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMekkoChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateNestedAreaChartExamples();

        std::shared_ptr<UltraCanvasUIElement> CreateVennDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSWOTDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePerformanceMatrixExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateParliamentDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateFishboneDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMatrixDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTickerBoardExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTimelineDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateTimelineChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateWordCloudExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateDendrogramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateBlockDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateClassDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSequenceDiagramExamples();

        std::shared_ptr<UltraCanvasUIElement> CreateFlowChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreatePertChartExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateNodeDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateERDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateGourceTreeExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateGitGraphExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateAdjacencyDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateArcDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateRequirementDiagramExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMindMapExamples();
        std::shared_ptr<UltraCanvasContainer> CreateExampleDiagramSection();
        std::shared_ptr<UltraCanvasUIElement> CreateCompositorDiagramExamples();

        std::shared_ptr<UltraCanvasUIElement> CreateFlowchartExample();
        std::shared_ptr<UltraCanvasUIElement> CreateSystemArchitectureExample();

        std::shared_ptr<UltraCanvasUIElement> CreateTreeMapExamples();

#ifdef ULTRACANVAS_PLUGIN_PDF
        std::shared_ptr<UltraCanvasUIElement> CreatePDFExamples();
#endif
        std::shared_ptr<UltraCanvasUIElement> CreateSVGVectorExamples();
        // Editing a VectorDocument on an UltraCanvasVectorCanvas with the
        // VectorEdit layer, the Bezier node model and the gradient editor.
        std::shared_ptr<UltraCanvasUIElement> CreateVectorCanvasExamples();

        // FileLoader module page: Overview / Details / Examples tabs, the last one
        // an interactive Open / Save playground across the supported file families.
        std::shared_ptr<UltraCanvasUIElement> CreateFileLoaderExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateLocalisationExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateThemeExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSystemDialogsExamples();
#ifdef HAS_LIBVIPS
        // PixelFX module page: Overview / Details / Examples tabs, the last one an
        // interactive image-processing playground (sample image + function tree +
        // per-function options).
        std::shared_ptr<UltraCanvasUIElement> CreatePixelFXExamples();
#endif
        // AudioFX module page: Overview / Details / Examples tabs, the last one an
        // interactive audio-effect playground (sample track + effect tree +
        // per-effect options, with waveform display and playback).
        std::shared_ptr<UltraCanvasUIElement> CreateAudioFXExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateMarkdownDocScreen(const std::string& filename);
        // Composite module documentation screen: short intro (Markdown) on top, an
        // optional rendered SVG module diagram in the middle, and the full README
        // (Markdown) scrolling below. moduleDir is a folder under the resources dir
        // (e.g. "Docs/Modules/UltraAI") that may contain intro.md, a diagram named
        // after the module (e.g. "UltraAI.svg") and README.md. A missing intro.md /
        // diagram is skipped gracefully, so the screen degrades to a plain README
        // view until those assets are added.
        std::shared_ptr<UltraCanvasUIElement> CreateModuleDocScreen(const std::string& moduleDir);
#ifdef ULTRACANVAS_DEMO_HAS_SMARTHOME
        // The Smart Home module's panel on its simulated home
        // (UltraCanvasSmartHomeExamples.cpp); built when SmartHomeUI is.
        std::shared_ptr<UltraCanvasUIElement> CreateSmartHomeExamples();
#endif
        // Overview page for the "ULTRA OS modules" category node itself: the ULTRA OS
        // diagram (media/diagrams/ULTRA-OS.svg) plus the descriptive overview text.
        std::shared_ptr<UltraCanvasUIElement> CreateUltraOSInfoScreen();
        // Dependencies & Third Party libraries table (UltraCanvasListView-based)
        std::shared_ptr<UltraCanvasUIElement> CreateDependenciesExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateBarcodeExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateQRCodeExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateGPIOExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateScannerSupportExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateIODeviceManagerExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateLayoutExamples();
#ifdef ULTRACANVAS_HAS_CDR_PLUGIN
        std::shared_ptr<UltraCanvasUIElement> CreateCDRVectorExamples();
#endif
#ifdef ULTRACANVAS_HAS_XAR_PLUGIN
        std::shared_ptr<UltraCanvasUIElement> CreateXARVectorExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateEPSVectorExamples();
#endif
#ifdef ULTRACANVAS_HAS_VECTOR_PLUGIN
        std::shared_ptr<UltraCanvasUIElement> CreateDWGVectorExamples();
#endif
#ifdef ULTRACANVAS_HAS_VECTOR_PLUGIN
        // Adobe Illustrator artwork: the Vector plugin's AIConverter reads
        // media/vector/AI, whose artwork lives in the files' Illustrator
        // private data rather than in their PDF page; a PDF-compatible .ai
        // falls back to the PDF view where that plugin is built.
        std::shared_ptr<UltraCanvasUIElement> CreateAIVectorExamples();
#endif
        // STL 3D models (3D Graphics category): the Models/STL loader is part of the
        // core library, so this page is always available - it falls back to a mesh
        // summary when the build has no GL.
        std::shared_ptr<UltraCanvasUIElement> CreateSTLModelExamples();
#ifdef ULTRACANVAS_HAS_MODELS_PLUGIN
        // Every other 3D format (3D Graphics category): 3DS, COLLADA, FBX,
        // Alembic, DirectX .x, MilkShape and STEP, read through the Models
        // plugin's dispatch into one ModelDocument. Guarded because the plugin
        // is an option; the STL page above is not, since its loader is in core.
        //
        // One page per format, the way STL has its own: `extension` names the
        // format to show ("3ds", "dae", "step", ...) and the page carries only
        // that format's samples. An empty extension keeps the original
        // all-formats survey, which nothing registers but the code stays
        // honest about.
        std::shared_ptr<UltraCanvasUIElement> CreateModelFormatsExamples(
                const std::string& extension = ""
        );
#endif
#ifdef ULTRACANVAS_HAS_OCR_PLUGIN
        std::shared_ptr<UltraCanvasUIElement> CreateOCRExamples();
#endif
#ifdef ULTRACANVAS_HAS_VECTORIZER_PLUGIN
        std::shared_ptr<UltraCanvasUIElement> CreateVectorizerExamples();
#endif
        std::shared_ptr<UltraCanvasUIElement> CreateTextRenderingSettingsExamples();
        std::shared_ptr<UltraCanvasUIElement> CreateSpellCheckerExamples();
#ifdef ULTRACANVAS_DEMO_HAS_TRANSLATION
        std::shared_ptr<UltraCanvasUIElement> CreateTranslationExamples();
#endif
        std::shared_ptr<UltraCanvasUIElement> CreateImagePerformanceTest();
        std::shared_ptr<UltraCanvasContainer> CreateBitmapFormatDemoPage(
                const std::string& format,
                const std::string& sampleImagePath,
                int baseId = 1800
        );

        // ===== APPLICATION LIFECYCLE =====
        // showInfoWindow = false starts without the "About UltraCanvas" window
        // (main.cpp: --no-about, and implied by --component), so a page can be
        // opened and screenshotted without a click.
        void Run(bool showInfoWindow = true);
        void Shutdown();
    };

// ===== DEMO CATEGORY HELPER CLASS =====
    class DemoCategoryBuilder {
    private:
        UltraCanvasDemoApplication* app;
        DemoCategory category;

    public:
        DemoCategoryBuilder(UltraCanvasDemoApplication* application, DemoCategory cat)
                : app(application), category(cat) {}

        DemoCategoryBuilder& AddItem(const std::string& id, const std::string& name,
                                     const std::string& description, ImplementationStatus status,
                                     std::function<std::shared_ptr<UltraCanvasUIElement>()> creator,
                                     const std::string& sourceFile = "",
                                     const std::string& docFile = "");

        DemoCategoryBuilder& AddVariant(const std::string& itemId, const std::string& variant);
    };

// ===== FACTORY FUNCTIONS =====
    std::unique_ptr<UltraCanvasDemoApplication> CreateDemoApplication();

// ===== MEDIA VIEWER (full-size bitmaps, vector drawings, 3D models) =====
    void ShowInMediaViewer(const std::string& path);

// ===== ICONS =====
    // A file of media/icons/, e.g. DemoIconPath("menu/save.svg").
    inline std::string DemoIconPath(const std::string& relativePath) {
        return NormalizePath(GetResourcesDir() + "media/icons/" + relativePath);
    }

    // A flat icon of media/icons/ on a button, drawn in the button's text
    // colour (as a mask), in place of an emoji or a symbol in its label.
    // ButtonIconPosition::Center shows the icon alone.
    inline void SetFlatButtonIcon(UltraCanvasButton& button, const std::string& relativePath,
                                  ButtonIconPosition position = ButtonIconPosition::Left, int size = 16) {
        button.SetIcon(DemoIconPath(relativePath));
        button.SetIconSize(size, size);
        button.SetIconPosition(position);
        button.SetUseIconAsMask(true);
    }

} // namespace UltraCanvas