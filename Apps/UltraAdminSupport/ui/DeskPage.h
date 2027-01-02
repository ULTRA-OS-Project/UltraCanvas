// Apps/UltraAdminSupport/ui/DeskPage.h
// A page of the portal's desk as this application draws it. The portal says
// what a page holds - facts, texts, tables, pictures, files, what was done -
// and which buttons it has (Server/UltraStorePortal, desk/sheets.py); here is
// how each of these looks, whatever it is about.
//
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRAADMINSUPPORT_DESKPAGE_H
#define ULTRAADMINSUPPORT_DESKPAGE_H

#include "SupportUi.h"

#include "../../UltraAdminShared/ui/ActionDialog.h"

#include "UltraCanvasWindow.h"

#include <functional>
#include <string>
#include <vector>

namespace UltraAdminSupport {

// Words of the portal's own, in the reader's language (DeskTexts.cpp); as
// they came where this application does not know them.
std::string DeskText(const std::string& label);

// What a cell says: a moment and an amount as their reader writes them.
std::string CellText(const DeskCell& cell);
// Whether an address the portal sent is one of the web: nothing else is opened.
bool OfTheWeb(const std::string& address);
UltraCanvas::BadgeVariant ToneVariant(const std::string& tone);
// The badges of a page or an entry, beside each other.
Container MakeBadges(const std::string& id, const std::vector<DeskBadge>& badges);

// What a page needs of the window it is in.
struct DeskView {
    UltraCanvas::UltraCanvasWindowBase* window;
    Async& async;
    Portal store;
    std::function<bool(const Target&)> opens;           // whether this application has that page, for who is signed in
    std::function<void(const Target&)> open;
    std::function<void(const std::string&)> notice;
};
void AddBlocks(const Container& pane, const std::string& id, const std::vector<DeskBlock>& blocks, const DeskView& view);

// What an act asks for, as a dialog's fields, and what was filled in as the portal reads it.
UltraAdmin::Action ActionOf(const DeskAct& act);
std::map<std::string, std::string> FieldsOf(const DeskAct& act, const UltraAdmin::Values& values);

// Something that is shown this one time and then nowhere: the blocks in a
// dialog, or a letter with its code, to be printed from there.
void ShowOnce(UltraCanvas::UltraCanvasWindowBase* window, const std::string& title, const std::string& said, const std::vector<DeskBlock>& blocks, const DeskView& view);
void ShowLetter(UltraCanvas::UltraCanvasWindowBase* window, const std::string& said, const DeskLetter& letter);

} // namespace UltraAdminSupport

#endif // ULTRAADMINSUPPORT_DESKPAGE_H
