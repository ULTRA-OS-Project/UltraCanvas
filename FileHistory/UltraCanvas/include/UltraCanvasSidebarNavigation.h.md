# UltraCanvas/include/UltraCanvasSidebarNavigation.h

- **1.3.1** (2027-01-01) cornerRadius is the theme's (ThemeRadius) unless a number of pixels is set
- **1.3.0** a row is as tall as its text needs: SidebarStyle's itemHeight, sectionHeight and badgeHeight are the least (ItemHeight, SectionHeight, BadgeHeight), so the list grows with the desktop's font size and text scale instead of clipping its labels
- **1.2.0** SidebarStyle::iconsAsMask, SetIconsAsMask: line icons in the item's text colour, so black icons show on a dark look; SidebarItem::iconInOwnColors, SetItemIconInOwnColors keep a coloured icon out of it
- **1.1.0** SidebarStyle::FromTheme, ApplyTheme: the sidebar follows the theme; a SetStyle by hand stops the following
- **1.0.0**
