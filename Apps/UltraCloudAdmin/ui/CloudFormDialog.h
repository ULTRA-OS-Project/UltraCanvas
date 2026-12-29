// Apps/UltraCloudAdmin/ui/CloudFormDialog.h
// The dialog the pages change things with: a form, a line for what is wrong,
// Cancel and Save.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#pragma once
#ifndef ULTRACLOUDADMIN_CLOUDFORMDIALOG_H
#define ULTRACLOUDADMIN_CLOUDFORMDIALOG_H

#include "../../UltraAffiliates/ui/AffiliateUi.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasModalDialog.h"

#include <memory>
#include <string>

namespace UltraCloudAdmin {

// What the caller sets a click on, and what it writes a refusal into. Closing
// the dialog ends it; an answer that arrives after that finds `open` off.
struct FormDialog {
    std::shared_ptr<UltraCanvas::UltraCanvasModalDialog> dialog;
    std::shared_ptr<UltraCanvas::UltraCanvasLabel> error;
    std::shared_ptr<UltraCanvas::UltraCanvasButton> save;
    std::shared_ptr<bool> open = std::make_shared<bool>(true);
};
// `scrolls`: the form is taller than the dialog and scrolls in it.
FormDialog MakeFormDialog(const std::string& id, const std::string& title, int width, int height, const UltraAffiliates::Ui::Form& form, bool scrolls);
void ShowFormDialog(const FormDialog& parts, UltraCanvas::UltraCanvasWindowBase* parent);

} // namespace UltraCloudAdmin

#endif // ULTRACLOUDADMIN_CLOUDFORMDIALOG_H
