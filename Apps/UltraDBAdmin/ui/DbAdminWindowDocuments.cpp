// Apps/UltraDBAdmin/ui/DbAdminWindowDocuments.cpp
// The window's fourth source: the Documents tab, where a MongoDB collection
// picked in the tree is read a page at a time (DbAdminDocuments), and the
// tree's menu on a MongoDB connection. A collection of another database than
// the connection's own is read on a session of that database
// (ConnectionStore::RegisterDatabase). A page and the count are read on
// UltraDatabase's workers (UltraDb_DocFindAsync, UltraDb_DocCountAsync) on a
// session apart from the writes (ConnectionStore::RegisterDatabaseReads),
// one after another in the order asked: a page or a count no longer wanted -
// another page, filter or collection asked for meanwhile - is cancelled,
// which on MongoDB stops every operation of its session, so never a save.
// Every write runs on the job queue; the editor holds the document selected
// as JSON, and Save replaces it whole, found by its _id - never by what else
// it holds. Export and Import move the documents to and from a file, on the
// job queue too, with a Stop.
// DbAdminWindow.h says what the window is.
// Version: 0.4.0 - the texts in the person's language (Tr / TrF / TrN); documentsFailed_ in place of reading
//                  "Not read" off the summary
// Version: 0.3.0 - pages and the count through UltraDb_DocFindAsync / UltraDb_DocCountAsync on a read
//                  session, the ones no longer wanted cancelled; Prev / Next / Find while a page is read;
//                  the collection's sessions registered again after a refresh closed them
// Version: 0.2.1 - an import that stops says how many went in, not "before it"
// Version: 0.2.0 - Export and Import
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "DbAdminWindow.h"

#include "DbAdminWindowParts.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasListSelection.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include <UltraLocalisation/UltraLocalisation.h>

#include <utility>

using namespace UltraCanvas;

namespace UltraDBAdmin {

using namespace window;

namespace {

const char* const kNewDocument = "{\n  \"name\": \"\"\n}\n";

// The file types a collection is written to and read from: no media format,
// so FileLoader's inventory has none - the dialogs name them.
void AddDocumentFileTypes(FileDialogOptions& options) {
    options.AddFilter(Tr("JSON Lines (a document per line)"), std::vector<std::string>{"jsonl", "ndjson"});
    options.AddFilter(Tr("JSON (an array of documents)"), std::vector<std::string>{"json"});
}

std::string FileName(const std::string& path) { return PathToUtf8(PathFromUtf8(path).filename()); }

} // namespace

std::shared_ptr<UltraCanvasContainer> DbAdminWindow::BuildDocumentsPage() {
    auto page = MakeTabPage("dbaDocumentsPage");
    auto bar = MakeToolbar("dbaDocumentsBar");
    documentFilter_ = CreateTextInput("dbaDocumentFilter", 0, 0, 200, kControlHeight);
    documentFilter_->layoutItem.SetFlexShrink(1);
    documentFilter_->SetFollowTheme(true);
    documentFilter_->SetShowValidationState(false);
    documentFilter_->SetPlaceholder(Tr("filter: {\"status\": \"open\"}"));
    documentFilter_->SetTooltip(Tr("A JSON object, as MongoDB's find takes it; empty for every document"));
    documentFilter_->onEnterPressed = [this](const std::string&) { FindDocuments(0); return true; };
    bar->AddChild(documentFilter_);
    documentSort_ = CreateTextInput("dbaDocumentSort", 0, 0, 120, kControlHeight);
    documentSort_->layoutItem.SetFlexShrink(1);
    documentSort_->SetFollowTheme(true);
    documentSort_->SetShowValidationState(false);
    documentSort_->SetPlaceholder(Tr("sort: {\"_id\": -1}"));
    documentSort_->SetTooltip(Tr("A JSON object: 1 ascending, -1 descending; empty for the store's order"));
    documentSort_->onEnterPressed = [this](const std::string&) { FindDocuments(0); return true; };
    bar->AddChild(documentSort_);
    documentFindButton_ = MakeActionButton("dbaDocumentFind", Tr("Find"), "filter",
                                           Tr("Read the documents the filter finds"));
    documentFindButton_->SetOnClick([this]() { FindDocuments(0); });
    bar->AddChild(documentFindButton_);
    documentPrevButton_ = MakeActionButton("dbaDocumentPrev", "", "previous", Tr("The page before"));
    documentPrevButton_->SetOnClick([this]() { if (documentsPage_ > 0) FindDocuments(documentsPage_ - 1); });
    bar->AddChild(documentPrevButton_);
    documentNextButton_ = MakeActionButton("dbaDocumentNext", "", "next", Tr("The page after"));
    documentNextButton_->SetOnClick([this]() { FindDocuments(documentsPage_ + 1); });
    bar->AddChild(documentNextButton_);
    bar->AddChild(MakeBarDivider("dbaDocumentsDivider"));
    documentNewButton_ = MakeActionButton("dbaDocumentNew", Tr("New"), "add",
                                          Tr("Write a new document below and Save it"));
    documentNewButton_->SetOnClick([this]() { NewDocument(); });
    bar->AddChild(documentNewButton_);
    documentSaveButton_ = MakeActionButton(
        "dbaDocumentSave", Tr("Save"), "apply",
        Tr("Insert the new document, or replace the one selected with the text below"));
    documentSaveButton_->SetOnClick([this]() { SaveDocument(); });
    bar->AddChild(documentSaveButton_);
    documentDeleteButton_ = MakeActionButton("dbaDocumentDelete", Tr("Delete"), "delete",
                                             Tr("Delete the selected document"), ButtonRole::Danger);
    documentDeleteButton_->SetOnClick([this]() { DeleteDocument(); });
    bar->AddChild(documentDeleteButton_);
    bar->AddChild(MakeBarDivider("dbaDocumentsTransferDivider"));
    documentExportButton_ = MakeActionButton("dbaDocumentExport", Tr("Export"), "export",
                                             Tr("Write the documents the filter finds, in its sort, to a file"));
    documentExportButton_->SetOnClick([this]() { ExportDocuments(); });
    bar->AddChild(documentExportButton_);
    documentImportButton_ = MakeActionButton("dbaDocumentImport", Tr("Import"), "import",
                                             Tr("Insert the documents of a JSON Lines or JSON file"));
    documentImportButton_->SetOnClick([this]() { ImportDocuments(); });
    bar->AddChild(documentImportButton_);
    documentStopButton_ = MakeActionButton("dbaDocumentStop", "", "stop", Tr("Stop the export or import"));
    documentStopButton_->SetOnClick([this]() { *documentsStop_ = true; });
    bar->AddChild(documentStopButton_);
    documentsInfo_ = MakeBarStatus("dbaDocumentsInfo");
    bar->AddChild(documentsInfo_);
    page->AddChild(bar);
    PinToolbar(bar);

    auto split = CreateVerticalSplitPane("dbaDocumentsSplit", 0, 0, 0, 0);
    split->SetElementSize(CSSLayout::Dimension::Auto(), CSSLayout::Dimension::Auto());
    StylePanes(split);
    auto listPane = split->AddPane(2.0);
    auto textPane = split->AddPane(3.0);
    split->SetPaneMinSize(0, 80);
    split->SetPaneMinSize(1, 80);
    MakePlainColumn(listPane);
    MakePlainColumn(textPane);

    documentModel_ = std::make_shared<DocumentModel>();
    documentView_ = MakeList("dbaDocuments", documentModel_);
    documentView_->onSelectionChanged = [this](const std::vector<int>& rows) {
        ShowDocument(rows.empty() ? -1 : rows.front());
    };
    FillWith(listPane, documentView_);

    documentText_ = std::make_shared<UltraCanvasTextArea>("dbaDocumentText");
    documentText_->ApplyCodeStyle("JSON");
    FrameLine(documentText_);
    documentText_->SetWordWrap(true);
    documentText_->SetReadOnly(true);
    FillWith(textPane, documentText_);
    FillWith(page, split);
    UpdateDocumentsBar();
    return page;
}

int DbAdminWindow::SelectedDocument() const {
    IListSelection* selection = documentView_ ? documentView_->GetSelection() : nullptr;
    if (!selection) return -1;
    const std::vector<int> rows = selection->GetSelectedRows();
    return rows.empty() ? -1 : rows.front();
}

void DbAdminWindow::OpenDocuments(const NodeRef& ref) {
    const ConnectionSpec* spec = store_.Find(ref.connectionId);
    if (!spec || !spec->IsMongo()) return;
    const bool same = documentsRef_.connectionId == ref.connectionId && documentsRef_.schema == ref.schema &&
                      documentsRef_.name == ref.name;
    tabs_->SetActiveTab(kDocumentsTab);
    if (same && !documentsSession_.empty()) return;
    std::string session, reads;
    UltraDbResult registered = store_.RegisterDatabase(*spec, ref.schema, session);
    if (registered) registered = store_.RegisterDatabaseReads(*spec, ref.schema, reads);
    if (!registered) { SetStatus(registered.message, true); return; }
    CancelDocumentReads();         // the collection shown before: its page and count
    documentsRef_ = ref;
    documentsSession_ = session;
    documentsReadSession_ = reads;
    documentFilter_->SetText("");
    documentSort_->SetText("");
    FindDocuments(0);
}

bool DbAdminWindow::DocumentSessions() {
    const ConnectionSpec* spec = store_.Find(documentsRef_.connectionId);
    if (!spec || documentsSession_.empty()) return false;
    // Registered once; a refresh of the connection closes another
    // database's sessions, so they are registered again here.
    std::string session, reads;
    UltraDbResult registered = store_.RegisterDatabase(*spec, documentsRef_.schema, session);
    if (registered) registered = store_.RegisterDatabaseReads(*spec, documentsRef_.schema, reads);
    if (!registered) {
        SetStatus(registered.message, true);
        return false;
    }
    documentsSession_ = session;
    documentsReadSession_ = reads;
    return true;
}

void DbAdminWindow::CancelDocumentReads() {
    for (UltraDbHandle* h : {&documentsPageQuery_, &documentsCountQuery_}) {
        if (*h != UltraDbInvalidHandle) UltraDb_CancelAsync(*h);
        *h = UltraDbInvalidHandle;
    }
    ++documentsGen_;               // what is still on its way is dropped
    ++documentsCountGen_;
    documentsReading_ = false;
}

void DbAdminWindow::FindDocuments(size_t page) {
    if (documentsRef_.connectionId.empty() || documentsSession_.empty()) { UpdateDocumentsBar(); return; }
    DocumentQuery query;
    query.filter = documentFilter_->GetText();
    query.sort = documentSort_->GetText();
    query.pageSize = kDocumentPageSize;
    std::string problem = CheckJsonObject(query.filter, Tr("The filter"));
    if (problem.empty()) problem = CheckJsonObject(query.sort, Tr("The sort"));
    if (!problem.empty()) {
        documentsSummary_ = TrF("Not read: {0}", problem);
        documentsFailed_ = true;
        UpdateDocumentsBar();
        return;
    }
    if (!DocumentSessions()) return;
    // A new filter is counted again; the next page of the same is not.
    const bool recount = query.filter != documentsQuery_.filter || page == 0;
    documentsQuery_ = query;
    const uint64_t generation = ++documentsGen_;
    documentsPage_ = page;         // the page asked for: Prev and Next go on from it
    documentsReading_ = true;
    documentsSummary_.clear();
    documentsFailed_ = false;
    UpdateDocumentsBar();
    // The page asked for before is not wanted any more: still waiting, it
    // never runs; running, it is stopped on the server.
    if (documentsPageQuery_ != UltraDbInvalidHandle) UltraDb_CancelAsync(documentsPageQuery_);
    std::weak_ptr<char> alive = alive_;
    UltraDbResult error;
    documentsPageQuery_ = UltraDBAdmin::FindDocumentsAsync(
        documentsReadSession_, documentsRef_.name, query, page,
        [this, alive, generation, page](UltraDbResult result, std::vector<std::string> documents) {
            PostIfAlive(alive, [this, generation, page, result = std::move(result),
                                documents = std::move(documents)]() mutable {
                ApplyDocuments(generation, page, result, std::move(documents));
            });
        },
        error);
    if (documentsPageQuery_ == UltraDbInvalidHandle) ApplyDocuments(generation, page, error, {});
    if (recount) CountDocuments();
}

void DbAdminWindow::ApplyDocuments(uint64_t generation, size_t page, const UltraDbResult& result,
                                   std::vector<std::string> documents) {
    if (generation != documentsGen_) return;   // another page was asked for: this one was cancelled or is stale
    documentsPageQuery_ = UltraDbInvalidHandle;
    documentsReading_ = false;
    if (!result) {
        documentsSummary_ = TrF("Not read: {0}", OneLine(result.message));
        documentsFailed_ = true;
        UpdateDocumentsBar();
        return;
    }
    if (documentView_->GetSelection()) documentView_->GetSelection()->Clear();
    const size_t shown = documents.size();
    documentModel_->Replace(std::move(documents));
    documentNew_ = false;
    // The document just saved, selected again.
    int again = -1;
    for (int row = 0; again < 0 && !documentReselect_.empty() && row < documentModel_->GetRowCount(); ++row)
        if (DocumentId(*documentModel_->At(row)) == documentReselect_) again = row;
    documentReselect_.clear();
    if (again >= 0 && documentView_->GetSelection()) documentView_->GetSelection()->Select(again);
    ShowDocument(again);
    const size_t first = page * static_cast<size_t>(kDocumentPageSize);
    documentsSummary_ = shown == 0 ? (page == 0 ? Tr("No documents") : Tr("No more documents"))
                                   : std::to_string(first + 1) + "-" + std::to_string(first + shown);
    documentsFailed_ = false;
    UpdateDocumentsBar();
}

void DbAdminWindow::CountDocuments() {
    documentsCount_ = -1;
    const uint64_t generation = ++documentsCountGen_;
    // An older filter's or collection's count is not wanted any more.
    if (documentsCountQuery_ != UltraDbInvalidHandle) UltraDb_CancelAsync(documentsCountQuery_);
    std::weak_ptr<char> alive = alive_;
    UltraDbResult error;
    documentsCountQuery_ = UltraDBAdmin::CountDocumentsAsync(
        documentsReadSession_, documentsRef_.name, documentsQuery_,
        [this, alive, generation](UltraDbResult result, int64_t count) {
            PostIfAlive(alive, [this, generation, result = std::move(result), count]() {
                // Still the collection and filter shown: paging keeps the count.
                if (generation != documentsCountGen_) return;
                documentsCountQuery_ = UltraDbInvalidHandle;
                documentsCount_ = result ? count : -1;
                UpdateDocumentsBar();
            });
        },
        error);
    // Not started: the bar shows no count, as for one that failed.
}

void DbAdminWindow::ShowDocument(int row) {
    const std::string* document = documentModel_->At(row);
    if (row >= 0) documentNew_ = false;
    if (!documentNew_) {
        documentEditing_ = document ? *document : std::string();
        documentText_->SetText(document ? IndentJson(*document) : std::string(), false);
    }
    UpdateDocumentsBar();
}

void DbAdminWindow::NewDocument() {
    if (documentsRef_.connectionId.empty()) return;
    if (documentView_->GetSelection()) documentView_->GetSelection()->Clear();
    documentNew_ = true;
    documentEditing_.clear();
    documentText_->SetText(kNewDocument, false);
    documentText_->SetFocus(true);
    UpdateDocumentsBar();
}

void DbAdminWindow::SaveDocument() {
    const ConnectionSpec* spec = store_.Find(documentsRef_.connectionId);
    if (!spec || documentsBusy_ || documentsReading_) return;
    const std::string blocked = WriteBlockReason(*spec);
    if (!blocked.empty()) { SetStatus(blocked, true); return; }
    if (!documentNew_ && documentEditing_.empty()) return;
    const std::string edited = documentText_->GetText();
    const std::string problem = CheckJsonObject(edited, Tr("The document"));
    if (!problem.empty()) { SetStatus(problem, true); return; }
    if (!DocumentSessions()) return;
    const std::string original = documentNew_ ? std::string() : documentEditing_;
    const std::string session = documentsSession_;
    const std::string collection = documentsRef_.name;
    const size_t page = documentsPage_;
    auto write = [this, session, collection, original, edited, page]() {
        documentsBusy_ = true;
        UpdateDocumentsBar();
        const uint64_t generation = documentsGen_;
        Background([this, session, collection, original, edited, page, generation]() -> std::function<void()> {
            std::string message;
            const UltraDbResult result = UltraDBAdmin::SaveDocument(session, collection, original, edited, message);
            return [this, result, message, original, page, generation]() {
                documentsBusy_ = false;
                if (!result) { SetStatus(result.message, true); UpdateDocumentsBar(); return; }
                SetStatus(message);
                if (generation != documentsGen_) return;
                documentReselect_ = original.empty() ? std::string() : DocumentId(original);
                FindDocuments(page);
            };
        });
    };
    // A production database's documents are not changed without a word.
    if (spec->production) {
        const std::string label = documentsRef_.schema + "." + collection;
        UltraCanvasDialogManager::ShowConfirmation(
            original.empty() ? TrF("Insert this document into {0} on the production connection {1}?", label, spec->name)
                             : TrF("Replace this document of {0} on the production connection {1}?", label, spec->name),
            original.empty() ? Tr("Insert a document") : Tr("Replace a document"),
            [write](bool confirmed) { if (confirmed) write(); }, window_.get());
        return;
    }
    write();
}

void DbAdminWindow::DeleteDocument() {
    const ConnectionSpec* spec = store_.Find(documentsRef_.connectionId);
    const std::string* document = documentModel_->At(SelectedDocument());
    if (!spec || !document || documentsBusy_ || documentsReading_) return;
    const std::string blocked = WriteBlockReason(*spec);
    if (!blocked.empty()) { SetStatus(blocked, true); return; }
    if (!DocumentSessions()) return;
    const std::string doomed = *document;
    const std::string session = documentsSession_;
    const std::string collection = documentsRef_.name;
    const size_t page = documentsPage_;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Delete the document {0} from {1}?", DocumentId(doomed), documentsRef_.schema + "." + collection) +
            (spec->production ? " " + TrF("This is the production connection {0}.", spec->name) : std::string()),
        Tr("Delete a document"),
        [this, doomed, session, collection, page](bool confirmed) {
            if (!confirmed) return;
            documentsBusy_ = true;
            UpdateDocumentsBar();
            Background([this, doomed, session, collection, page]() -> std::function<void()> {
                int64_t deleted = 0;
                const UltraDbResult result = UltraDBAdmin::DeleteDocument(session, collection, doomed, deleted);
                return [this, result, deleted, page]() {
                    documentsBusy_ = false;
                    if (!result) { SetStatus(result.message, true); UpdateDocumentsBar(); return; }
                    SetStatus(deleted == 1 ? Tr("Deleted the document.")
                                           : Tr("No document had that _id any more: it was deleted meanwhile."));
                    FindDocuments(page);
                };
            });
        },
        window_.get());
}

void DbAdminWindow::ExportDocuments() {
    if (documentsRef_.connectionId.empty() || documentsSession_.empty() || documentsTransfer_) return;
    // What the bar shows is what is written: the filter and sort as typed.
    DocumentQuery query;
    query.filter = documentFilter_->GetText();
    query.sort = documentSort_->GetText();
    std::string problem = CheckJsonObject(query.filter, Tr("The filter"));
    if (problem.empty()) problem = CheckJsonObject(query.sort, Tr("The sort"));
    if (!problem.empty()) { SetStatus(TrF("Not exported: {0}", problem), true); return; }
    if (!DocumentSessions()) return;
    const std::string label = documentsRef_.schema + "." + documentsRef_.name;
    FileDialogOptions options;
    options.SetTitle(TrF("Export {0}", label))
        .SetDefaultFileName(documentsRef_.name + ".jsonl")
        .SetParentWindow(window_.get());
    AddDocumentFileTypes(options);
    const std::string session = documentsSession_;
    const std::string collection = documentsRef_.name;
    UltraCanvasFileLoader::SaveFileDialog(options, [this, session, collection, query](DialogResult result,
                                                                                      const std::string& path) {
        if (result != DialogResult::OK || path.empty() || documentsTransfer_) return;
        const std::string name = FileName(path);
        RunDocumentsTransfer(TrF("Exporting to {0}", name), false,
                             [session, collection, query, path, name](const std::atomic<bool>* stop,
                                                                      const std::function<void(size_t)>& progress,
                                                                      std::string& message) {
                                 size_t written = 0;
                                 const UltraDbResult r =
                                     UltraDBAdmin::ExportDocuments(session, collection, query, path,
                                                                   DocumentFileFormatOf(path), written, stop, progress);
                                 if (r)
                                     message = TrF(TrN("Exported {0} document to {1}.",
                                                       "Exported {0} documents to {1}.",
                                                       static_cast<long long>(written)),
                                                   Grouped(static_cast<int64_t>(written)), name);
                                 return r;
                             });
    });
}

void DbAdminWindow::ImportDocuments() {
    const ConnectionSpec* spec = store_.Find(documentsRef_.connectionId);
    if (!spec || documentsSession_.empty() || documentsTransfer_) return;
    const std::string blocked = WriteBlockReason(*spec);
    if (!blocked.empty()) { SetStatus(blocked, true); return; }
    if (!DocumentSessions()) return;
    const std::string label = documentsRef_.schema + "." + documentsRef_.name;
    FileDialogOptions options;
    options.SetTitle(TrF("Import documents into {0}", label)).SetParentWindow(window_.get());
    AddDocumentFileTypes(options);
    options.AddFilter(Tr("All files"), std::vector<std::string>{"*"});
    const std::string id = spec->id;
    const std::string session = documentsSession_;
    const std::string collection = documentsRef_.name;
    UltraCanvasFileLoader::OpenFileDialog(options, [this, id, session, collection, label](DialogResult result,
                                                                                          const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        const std::string name = FileName(path);
        SetStatus(TrF("Reading {0}…", name));
        // FileLoader reads it, and unpacks a .gz.
        Background([this, id, session, collection, label, path, name]() -> std::function<void()> {
            const FileBytesResult file = UltraCanvasFileLoader::LoadFile(path);
            std::vector<std::string> documents;
            std::string error = file.success ? std::string() : file.error;
            if (file.success)
                SplitDocuments(std::string(file.bytes.begin(), file.bytes.end()), documents, error);
            return [this, id, session, collection, label, name, documents, error]() {
                const ConnectionSpec* spec = store_.Find(id);
                if (!spec) return;
                if (!error.empty()) { SetStatus(TrF("{0} cannot be imported: {1}", name, error), true); return; }
                if (documents.empty()) { SetStatus(TrF("{0} holds no documents.", name), true); return; }
                const size_t count = documents.size();
                auto run = [this, session, collection, name, documents]() {
                    if (documentsTransfer_) return;
                    RunDocumentsTransfer(
                        TrF("Importing {0}", name), true,
                        [session, collection, documents](const std::atomic<bool>* stop,
                                                         const std::function<void(size_t)>& progress,
                                                         std::string& message) {
                            DocumentImport done;
                            UltraDbResult r =
                                UltraDBAdmin::ImportDocuments(session, collection, documents, done, stop, progress);
                            const std::string inserted = Grouped(static_cast<int64_t>(done.inserted));
                            const long long count = static_cast<long long>(done.inserted);
                            const std::string duplicates = Grouped(static_cast<int64_t>(done.duplicates));
                            if (r) {
                                message = done.duplicates > 0
                                              ? TrF(TrN("Imported {0} document; left out {1} whose _id (or another "
                                                        "unique key) the collection already had.",
                                                        "Imported {0} documents; left out {1} whose _id (or another "
                                                        "unique key) the collection already had.",
                                                        count),
                                                    inserted, duplicates)
                                              : TrF(TrN("Imported {0} document.", "Imported {0} documents.", count),
                                                    inserted);
                            } else {
                                // What went in stays in.
                                r.message = r.code == UltraDbResultCode::Cancelled
                                                ? TrF("{0}: {1} inserted, {2} left out as already there", r.message,
                                                      inserted, duplicates)
                                                : TrF("{0} - {1} inserted, {2} left out as already there", r.message,
                                                      inserted, duplicates);
                            }
                            return r;
                        });
                };
                UltraCanvasDialogManager::ShowConfirmation(
                    TrF(TrN("Insert the {0} document of {1} into {2}?", "Insert the {0} documents of {1} into {2}?",
                            static_cast<long long>(count)),
                        Grouped(static_cast<int64_t>(count)), name, label) +
                        " " + Tr("A document whose _id the collection already has is left out; one it refuses for "
                                 "another reason ends the import.") +
                        (spec->production ? " " + TrF("This is the production connection {0}.", spec->name)
                                          : std::string()),
                    Tr("Import documents"), [run](bool confirmed) { if (confirmed) run(); }, window_.get());
            };
        });
    });
}

void DbAdminWindow::RunDocumentsTransfer(const std::string& label, bool reread, DocumentsWork work) {
    documentsTransfer_ = true;
    documentsStop_ = std::make_shared<std::atomic<bool>>(false);
    const std::shared_ptr<std::atomic<bool>> stop = documentsStop_;
    UpdateDocumentsBar();
    SetStatus(label + "…");
    std::weak_ptr<char> alive = alive_;
    auto progress = [this, alive, label](size_t done) {
        auto* app = UltraCanvasApplicationBase::GetCurrent();
        if (!app || alive.expired()) return;
        app->PostToUIThread([this, alive, label, done]() {
            if (!alive.expired() && documentsTransfer_)
                SetStatus(label + "… " + Grouped(static_cast<int64_t>(done)));
        });
    };
    Background([this, stop, progress, reread, work]() -> std::function<void()> {
        std::string message;
        const UltraDbResult result = work(stop.get(), progress, message);
        return [this, result, message, reread]() {
            documentsTransfer_ = false;
            if (result.code == UltraDbResultCode::Cancelled) SetStatus(result.message + ".");
            else if (!result) SetStatus(result.message, true);
            else SetStatus(message);
            UpdateDocumentsBar();
            if (reread) FindDocuments(0);
        };
    });
}

void DbAdminWindow::DropCollection(const NodeRef& ref) {
    const ConnectionSpec* spec = store_.Find(ref.connectionId);
    if (!spec) return;
    const std::string blocked = WriteBlockReason(*spec);
    if (!blocked.empty()) { SetStatus(blocked, true); return; }
    std::string session;
    const UltraDbResult registered = store_.RegisterDatabase(*spec, ref.schema, session);
    if (!registered) { SetStatus(registered.message, true); return; }
    const std::string label = ref.schema + "." + ref.name;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Drop the collection {0} with every document and index it holds? It cannot be undone.", label) +
            (spec->production ? " " + TrF("This is the production connection {0}.", spec->name) : std::string()),
        Tr("Drop a collection"),
        [this, ref, session, label](bool confirmed) {
            if (!confirmed) return;
            SetStatus(TrF("Dropping {0}…", label));
            Background([this, ref, session, label]() -> std::function<void()> {
                const UltraDbResult result = UltraDb_DocDropCollection(session, ref.name);
                return [this, ref, result, label]() {
                    if (!result) { SetStatus(result.message, true); return; }
                    SetStatus(TrF("Dropped {0}.", label));
                    if (documentsRef_.connectionId == ref.connectionId && documentsRef_.schema == ref.schema &&
                        documentsRef_.name == ref.name) {
                        CancelDocumentReads();
                        documentsRef_ = NodeRef();
                        documentsSession_.clear();
                        documentsReadSession_.clear();
                        documentModel_->Clear();
                        documentsSummary_.clear();
                        documentsFailed_ = false;
                        documentsCount_ = -1;
                        ShowDocument(-1);
                    }
                    RefreshSelected();
                };
            });
        },
        window_.get());
}

void DbAdminWindow::UpdateDocumentsBar() {
    if (!documentFindButton_) return;
    const ConnectionSpec* spec = store_.Find(documentsRef_.connectionId);
    const bool open = spec && !documentsSession_.empty();
    const std::string blocked = spec ? WriteBlockReason(*spec) : std::string();
    const bool selected = documentModel_->At(SelectedDocument()) != nullptr;
    documentFilter_->SetDisabled(!open);
    documentSort_->SetDisabled(!open);
    // Find, Prev and Next while a page is read: the one asked for last takes
    // its place. Not while a document is written - it is read again after.
    const bool busy = documentsBusy_ || documentsReading_;
    documentFindButton_->SetDisabled(!open || documentsBusy_);
    documentPrevButton_->SetDisabled(!open || documentsBusy_ || documentsPage_ == 0);
    documentNextButton_->SetDisabled(!open || documentsBusy_ ||
                                     documentModel_->GetRowCount() < static_cast<int>(kDocumentPageSize));
    documentNewButton_->SetDisabled(!open || busy || !blocked.empty());
    documentSaveButton_->SetDisabled(!open || busy || !blocked.empty() || (!documentNew_ && !selected));
    documentDeleteButton_->SetDisabled(!open || busy || !blocked.empty() || !selected || documentNew_);
    documentExportButton_->SetDisabled(!open || busy || documentsTransfer_);
    documentImportButton_->SetDisabled(!open || busy || documentsTransfer_ || !blocked.empty());
    documentStopButton_->SetDisabled(!documentsTransfer_);
    if (!blocked.empty())
        for (auto* button : {documentNewButton_.get(), documentSaveButton_.get(), documentDeleteButton_.get(),
                             documentImportButton_.get()})
            button->SetTooltip(blocked);
    // Read only until there is something to write: a new document, or a
    // document picked on a connection that may be written.
    documentText_->SetReadOnly(!open || !blocked.empty() || (!documentNew_ && !selected));
    // The bar says the page and the count; the tooltip names the collection.
    std::string text, tip;
    if (!open) {
        text = tip = Tr("Pick a collection of a MongoDB connection in the tree.");
    } else {
        if (documentsReading_) text = TrF("page {0}, reading…", documentsPage_ + 1);
        else if (documentsBusy_) text = Tr("writing…");
        else text = documentsSummary_.empty() ? std::string("-") : documentsSummary_;
        if (documentsCount_ >= 0) text = TrF("{0} of {1}", text, Grouped(documentsCount_));
        if (documentNew_) text = TrF("{0} - new, not saved", text);
        tip = documentsRef_.schema + "." + documentsRef_.name + ": " + text;
    }
    documentsInfo_->SetText(text);
    documentsInfo_->SetTooltip(tip);
    MessageInk(documentsInfo_, documentsFailed_);
}

void DbAdminWindow::ShowDocumentTreeMenu(const NodeRef& ref, const std::function<void()>& select) {
    const ConnectionSpec* spec = store_.Find(ref.connectionId);
    if (!spec) return;
    const std::string blocked = WriteBlockReason(*spec);
    if (ref.kind == NodeRef::Kind::Object) {
        menu_->AddItem(MenuItemData::Action(Tr("Documents"), IconPath("tab-documents"),
                                            [this, ref]() { OpenDocuments(ref); }));
        menu_->AddItem(MenuItemData::Action(Tr("Export documents"), IconPath("export"), [this, ref]() {
            OpenDocuments(ref);
            ExportDocuments();
        }));
        MenuItemData import = MenuItemData::Action(Tr("Import documents"), IconPath("import"), [this, ref]() {
            OpenDocuments(ref);
            ImportDocuments();
        });
        if (!blocked.empty()) { import.enabled = false; import.tooltip = blocked; }
        menu_->AddItem(import);
        menu_->AddItem(MenuItemData::Action(Tr("Copy name"), IconPath("copy"), [this, ref]() { CopyName(ref); }));
        menu_->AddItem(MenuItemData::Separator());
        MenuItemData drop = MenuItemData::Action(Tr("Drop collection"), IconPath("delete"),
                                                 [this, ref]() { DropCollection(ref); });
        if (!blocked.empty()) { drop.enabled = false; drop.tooltip = blocked; }
        menu_->AddItem(drop);
        return;
    }
    if (ref.kind == NodeRef::Kind::Connection)
        menu_->AddItem(MenuItemData::Action(Tr("Server"), IconPath("tab-server"), [this, select]() {
            select();
            tabs_->SetActiveTab(kServerTab);
            OnPageShown(kServerTab);
        }));
    menu_->AddItem(MenuItemData::Action(Tr("Refresh"), IconPath("refresh"),
                                        [this, select]() { select(); RefreshSelected(); }));
    if (ref.kind == NodeRef::Kind::Connection) {
        menu_->AddItem(MenuItemData::Action(Tr("Edit connection"), IconPath("edit"),
                                            [this, select]() { select(); EditConnection(); }));
        menu_->AddItem(MenuItemData::Action(Tr("Remove connection"), IconPath("delete"),
                                            [this, select]() { select(); RemoveConnection(); }));
    }
    menu_->AddItem(MenuItemData::Action(Tr("Copy name"), IconPath("copy"), [this, ref]() { CopyName(ref); }));
}

} // namespace UltraDBAdmin
