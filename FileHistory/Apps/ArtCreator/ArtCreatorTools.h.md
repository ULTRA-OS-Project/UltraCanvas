# Apps/ArtCreator/ArtCreatorTools.h

- **1.13.0** (2026-12-22) ArtToolContext::runCommand; GradientEnds, SetGradient: shared with scripts
- **1.12.0** the line width field has a list of widths and applies what is typed as it is typed; LineWidths; ArtToolContext::setLineWidth
- **1.11.1** the line gallery's logic is ArtCreatorLineGallery.h; ArtLineGallery::StyleOf
- **1.11.0** options shown as what they do: ArtOptionPreviews (a line with its arrowhead, profile, brush or dashes, a bevel, a colour run - rendered, not named), AddPictureDropdown, AddIconSwitch and AddIconToggles; ArtToolOptions::lineDash and the line gallery's dash patterns
- **1.10.0** ArtOptionBar and ArtOptionStrip: a tool's options as cells of the option bar, two rows of them; the ArtOptionWidgets helpers make a card's row or a bar's cell
- **1.9.0** ArtOptionWidgets::AddLineWidthRow / RefreshLineWidthRows (a 0.25 pt field and a preview at the zoom); ArtToolId::Spiral, Wave, Bubble and Crop, their options; AddLengthRow
- **1.8.0** rounded corners: ArtToolOptions::roundCorners and cornerRadius for rectangles, polygons and stars; ArtToolContext::lengthUnit
- **1.7.0** text is typed on the page: ArtToolContext::requestText starts typing at a point or in a text; ArtToolOptions' text attributes are the window's text bar's (italic, underline, strikethrough, alignment, line and letter spacing)
- **1.6.0** ArtToolContext::setRotationHandleStyle
- **1.5.0** ArtOptionWidgets::AddSection; AddSwitch takes icons
- **1.4.0** ArtToolContext::iconPath; ArtOptionWidgets::AddIconBar and AddSwitch
- **1.3.0** ArtToolContext::lockAspectRatio
- **1.2.0** ArtToolContext::iconPixel
- **1.1.0**
