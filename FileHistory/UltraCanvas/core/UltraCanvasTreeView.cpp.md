# UltraCanvas/core/UltraCanvasTreeView.cpp

- **1.24.1** Space with Super or Alt held is not the tree's key; Ctrl+Space only adds to a multi-selection
- **1.24.0** the room beside the scrollbar is ScrollbarStyle::Gutter(), placed again when it changed
- **1.23.1** SortChildNodes: names are in the order of the interface's language, accents with their letter
- **1.23.0** OnWheelTravel: a wheel event's measured travel scrolls the rows (ScrollByTravel)
- **1.22.0** ForgetDestroyedWindow reaches its scrollbar, which SetWindow reaches too
- **1.21.0** ScrollTo measures the rows first: a row that came on show since the last frame (its parent opened through TreeNode::Expand) is reached, not stopped short of at the old end of the list
- **1.20.0** a finger's drag scrolls the rows; one on the scrollbar is the bar's
- **1.19.0** SetNodeVisible: shows / hides a node and measures the rows again
- **1.18.0** the stock selection blue drawn as the theme's accent (UltraCanvasTheme::Accented)
- **1.17.0** SelectedRowTextColor: a selected row's text contrasts with the selection
- **1.11.0** the +/- box in its own border and symbol colours (SetExpandButtonColors)
- **1.8.0** TreeExpanderStyle::Chevron, the expand button as an arrow
- **1.7.0** a loading row (TreeNodeData::loading) slides a thin bar along its foot
- **1.6.0** SetFilterText: rows hidden by a filter (TreeNode::IsShown)
- **1.5.0** keys read UCKeys and work once the tree is focused; focus ring
- **1.3.0** GetRequiredWidth, the width the widest row on show needs
