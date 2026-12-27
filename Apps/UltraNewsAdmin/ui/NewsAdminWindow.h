// Apps/UltraNewsAdmin/ui/NewsAdminWindow.h
// ULTRA OS News Admin's window - where the team writes the posts the
// desktop's ULTRA OS News widget shows: the posts in a list (every one, the
// drafts and the scheduled ones too, filtered by state and category and
// searched), and the one chosen in an editor - title, address, category,
// summary, the post itself, a "Read more" link, pinned, when it is published
// and when it leaves the lists - saved, published now, withdrawn or deleted.
// Beside the editor a preview shows the post as it is being written: as the
// desktop's widget draws it and as the news page shows it. A saved post
// takes pictures: one is its cover, any stands in its text on a line of its
// own; the editor fetches their small files to show them.
//
// An operator signs in with their account at the UltraStore portal; what the
// role may do there decides what it may do here (writing is news.post: an
// admin's and a reviewer's; the others read).
//
// Version: 0.3.1 - a change of theme keeps the post in the editor, and what is not saved yet
// Version: 0.3.0 - pictures: the cover and the pictures in the text, in the editor and the preview
// Version: 0.2.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRANEWSADMIN_NEWSADMINWINDOW_H
#define ULTRANEWSADMIN_NEWSADMINWINDOW_H

#include "../../UltraFeedback/ui/FeedbackUi.h"   // the element helpers and the worker (Ui::, Async)
#include "../core/NewsAdminClient.h"

#include "UltraCanvasApplication.h"
#include "UltraCanvasButton.h"
#include "UltraCanvasCard.h"
#include "UltraCanvasCheckbox.h"
#include "UltraCanvasContainer.h"
#include "UltraCanvasDropdown.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextArea.h"
#include "UltraCanvasTextInput.h"
#include "UltraCanvasWindow.h"

#include <cstdint>
#include <map>
#include <set>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace UltraNewsAdmin {

// The texts a person reads for the service's words.
std::string CategoryLabel(const std::string& category);   // "Security"
std::string StateLabel(const std::string& state);         // "Scheduled"
UltraCanvas::BadgeVariant StateVariant(const std::string& state);

class NewsAdminWindow {
public:
    NewsAdminWindow(UltraCanvas::UltraCanvasApplication& app, NewsAdminSettings settings);
    ~NewsAdminWindow();

    bool Create();
    void Show();

private:
    // ----- building -----
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildTopBar();
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> BuildListPane();

    // ----- showing -----
    void Reload();
    void ShowPosts(const std::vector<Post>& posts);
    void Select(int64_t id);
    void ShowEditor(Post post);
    void RedrawEditor();           // a new theme: the same post, with what is typed and not saved
    void ShowEmpty(const std::string& text);
    void SetNotice(const std::string& text);
    // The preview beside the editor: shown or hidden, and drawn again from
    // the fields (at most once a turn of the loop, however fast one types).
    void SetPreviewShown(bool shown);
    // ----- pictures -----
    void ShowPictures();
    void AddPicture();
    void MakeCover(int64_t pictureId);
    void RemovePicture(const Picture& picture);
    void PutInText(const Picture& picture);
    void Recaption(int64_t pictureId, const std::string& caption);
    // The post as the service answered a picture call: its pictures and its
    // cover taken over, the fields as they are being written kept.
    void PicturesChanged(const Post& post);
    const Picture* PictureById(int64_t id) const;
    // An element showing a picture's file, fetched once and kept for the
    // window's life; `width` wide, as tall as the picture's shape makes it
    // (`height` > 0: that box, the picture fitted in).
    std::shared_ptr<UltraCanvas::UltraCanvasImageElement> PictureView(const std::string& id, const Picture& picture,
                                                                       const std::string& url, float width, float height = 0);
    void Fetched(const std::string& url, const std::string& bytes);
    void PreviewSoon();
    void ShowPreview();
    void UpdateAccount();

    // ----- acting -----
    bool SignedIn() const { return !settings_.token.empty(); }
    NewsAdminClient Service() const { return NewsAdminClient(settings_.url, settings_.token); }
    void OpenSignIn();
    void SignOut();
    void Connect();
    void NewPost();
    // The editor's fields as a post; nullopt (and a notice) when a time is no time.
    std::optional<Post> FromEditor();
    void SaveEditor(bool publishNow);
    void Withdraw();
    void DeletePost();
    void Answered(const Result<Post>& post, const std::string& done);
    void Failed(const Error& error);

    UltraCanvas::UltraCanvasApplication& app_;
    NewsAdminSettings settings_;
    NewsStaff staff_;
    PostFilter filter_;
    std::vector<Post> posts_;
    std::vector<std::pair<int64_t, UltraCanvas::UltraCanvasCard*>> cards_;
    Post editing_;                 // the post in the editor; id 0: a new one
    bool editorOpen_ = false;
    int64_t selected_ = 0;
    int listTurn_ = 0;
    int detailTurn_ = 0;
    int themeHandler_ = -1;
    bool previewShown_ = true;
    bool previewPending_ = false;
    // The pictures' files, decoded, by their address; those on the way, and
    // the elements waiting for them.
    std::map<std::string, std::shared_ptr<UltraCanvas::UCImage>> pictureFiles_;
    std::set<std::string> fetching_;
    std::vector<std::pair<std::string, std::weak_ptr<UltraCanvas::UltraCanvasImageElement>>> waiting_;

    std::shared_ptr<UltraCanvas::UltraCanvasWindow> window_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> search_;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> account_, newPost_, previewToggle_;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> notice_, listInfo_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> list_, editorPane_, previewPane_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> stateFilter_, categoryFilter_;

    // The editor's fields; gone with the post.
    std::shared_ptr<UltraCanvas::UltraCanvasTextInput> title_, slug_, summary_, link_, publishedAt_, expiresAt_;
    std::shared_ptr<UltraCanvas::UltraCanvasDropdown> category_;
    std::shared_ptr<UltraCanvas::UltraCanvasTextArea> body_;
    std::shared_ptr<UltraCanvas::UltraCanvasCheckbox> pinned_;
    std::shared_ptr<UltraCanvas::UltraCanvasContainer> picturesBox_;

    // Last: its destructor waits for the calls still under way.
    UltraFeedback::Async async_;
};

} // namespace UltraNewsAdmin

#endif // ULTRANEWSADMIN_NEWSADMINWINDOW_H
