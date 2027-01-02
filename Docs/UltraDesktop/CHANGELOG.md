#### 2027-01-02 *0.4.74*
- **The microphone and the camera can be switched off from the bar.** The
  microphone's and the webcam's panel begin with a *Switch off* button for all of
  them at once, for every program; the icon is struck through until they are
  switched on again. Linux and Windows. On Linux the camera's switch asks for the
  administrator's password, reaches cameras connected by USB and takes the
  camera's built-in microphone with it; on Windows a program that is already
  filming may keep its picture.
- The microphone's and the webcam's panels follow what happens while they are
  open.

#### 2027-01-02 *0.4.73*
- **A lost connection is explained in the system's language** in the radio and
  in the widgets that read a feed, no longer in the network library's English.

#### 2027-01-01 *0.4.72*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*. The tiles, the dock and the cards keep the desktop's own.

#### 2027-01-01 *0.4.71*
- **Radio stations' names have their umlauts again.** A few stood in the list as
  "WDR 4 S�dwestfalen": the directory the stations come from had lost the letter
  itself. The desktop now puts it back where another station's name or the
  station's own address tells which it was ("Südwestfalen", "Münsterland", "Köln").
- **A new widget goes where there is room for it on the screen**, before it goes
  under the others. On a board in rows - after *Arrange*, or from an earlier
  version - it always went to the end, below the edge, whatever room was in sight;
  it now takes the first gap it fits in, and the other cards stay where they are.
  A card with a list (news, radio, prices) is made a little lower when the gap is
  not as tall as it usually is.
- **The radio's stations of a country can be filtered by language.** With a country
  chosen, the globe's menu lists the languages its stations use: *Switzerland*,
  then *Deutsch*.

#### 2027-01-01 *0.4.70*
- **The clock settings' preview shows the day's name whole.** "Donnerstag" was cut
  to "Donnerst…" there, although the bar showed it in full.

#### 2027-01-01 *0.4.69*
- **The wallpaper can be any picture, drawing or 3D model**: *Change wallpaper...* offered only bitmap files. It now offers everything FileLoader makes a picture of - every bitmap format, layered images, drawings (SVG, DXF, DWG, CorelDRAW, Xara, Illustrator, EPS, EMF, WMF, ODG), PDFs and 3D models (STL, OBJ, STEP, 3DS, COLLADA and more).
- A drawing or a model is made into a picture of exactly each screen's size and sharpness, by *Wallpaper size*, in the background: what the screen showed stays until it is there. It is made anew when the screen's size changes, and is there at once at the next start.
- **The clock radio is readable on the bar.** At that size its red digits were
  thin and dark; they are a lighter red now, sharp, without the unlit segments
  behind them. With 12 hours a dot marks PM.
- **A twelfth clock design, the LCD watch**: dark digits on a grey-green display,
  for the bar's clock and the clock card.

#### 2026-12-31 *0.4.68*
- **The Windows installer asks which layout the desktop starts with**: *Taskbar
  and toolbar*, *Top strip and dock* or *One panel with labels*, each with its
  picture. Installed over an earlier version, *Keep the layout I have* is
  chosen.
- `UltraDesktop --set-layout bars`, `dock` or `panel` puts the layout into the
  settings and exits; a running desktop changes to it.

#### 2026-12-31 *0.4.67*
- The widget board and the apps window keep the room the scrollbar takes, in
  whatever width is chosen in UOS-Settings.

#### 2026-12-30 *0.4.66*
- **The loudspeaker's symbol shows what you hear through.** While the sound goes
  to headphones, a headset or earphones - by cable or by Bluetooth - it is a
  headset instead of a loudspeaker, and it is blue while the output, headset or
  loudspeaker, is connected by Bluetooth. The tooltip says it in words
  ("Headphones: 63%", with the Bluetooth device's name), and the volume panel is
  headed *Headphones*. A change shows within two seconds, volume and mute
  included; it was ten.

#### 2026-12-30 *0.4.65*
- **Asia and Australia is a map, as Europe and Africa is.** The Earth card and
  the live Earth background showed the round Earth under that name. The map is
  the Japanese weather satellite's, in natural colours, from India to New
  Zealand, with a new picture every ten minutes while it is day there; the
  round Earth is now *Asia and Australia as a globe*. A card or a background set
  to Asia and Australia shows the map from now on, and the globes already kept
  for looking back are under the globe.
- **The list of countries for a news feed can be scrolled with the mouse.** Its
  scrollbar did not answer, and the wheel neither, once a country's own list
  was open beside it - so the countries further down could not be reached.
- **A click on the Earth card's picture opens it in UltraViewer**, with twice the
  detail the card shows. The pointer over the picture looked like one that makes it
  larger, and a click did nothing. *Open the large picture* in the card's menu
  does the same, where it opened the browser. Without a connection the picture
  the card has kept is opened. The card is still moved by dragging the picture.

#### 2026-12-30 *0.4.64*
- **Super+Space no longer opens Applications** (Linux). Under a window manager
  that uses the Super key itself, switching the keyboard layout with it counted
  as the Super key pressed alone - which in turn did nothing. Super+click does
  not open it either.
- **The keyboard shortcuts can be chosen**: Applications (Super), switching
  between windows (Alt+Tab), the clipboard history (Super+V), snipping an area
  (Super+Shift+S) and locking the screen (Super+L) each take another
  combination or none, in UOS-Settings under *Desktop > Keyboard shortcuts*
  (`shortcuts` in `desktop.json`). The desktop takes a change over at once.
- The tooltips and menus of the clipboard and Snip buttons name the shortcut
  that works, and none where there is none.

#### 2026-12-30 *0.4.63*
- **With several monitors, everything opens on the one you clicked on.**
  UOS-Settings, UltraClipboard, UltraFiler, UltraMail and every other program
  of the suite started from the desktop opened on the main monitor; they open
  where the click was now. A program that runs already comes to the front there,
  and so do the Apps window, the Task Manager and the clock's settings.
- **A board or the clipboard open on another monitor comes over with one
  click.** The first click only closed it there.
- **Super, Super+V and Alt+Tab open on the monitor the mouse pointer is on,**
  no longer always on the main one.

#### 2026-12-29 *0.4.62*
- **The search for an application ignores capitals in every script, and accents may
  be left out**: "über" found no "Übersetzer"; now "uber" does too.
- **Programs you added are among the installed ones by their letter**, a name
  with an accent too: "Übersetzer" stood after "Z".
- **The desktop's shortcuts work under a Wayland compositor.** There no program
  may take a key for itself, so Super, Super+V and the others did nothing under
  labwc or sway. `UltraDesktop --command <name>` asks the running desktop for
  the applications, the clipboard panel, a screenshot, the lock, the running
  programs or the settings; a key binding of the compositor runs it. `applications`
  also closes the window it opened. ULTRA OS's session binds them all.
- **The Task Manager's buttons are shown whole.** *Show*, *Close* and *Kill
  task* were cut off at the bottom: a row was two pixels lower than its buttons
  need. The window can also no longer be made so narrow that the last button
  leaves the row - 800 px instead of 520, which holds every language's buttons.
- **The Task Manager's Memory page can be sorted.** A click on a column's title
  sorts by application, processes, memory or share of memory, a second one
  turns the order round, and a small triangle shows which column it is and
  which way. The list is then shown from its first row, and the order stays
  when it is read again; the page opens with the largest first, as before.
- **The Task Manager has a Memory page**: every application with the memory it
  holds, the largest first - its icon and name, how many processes it runs,
  their memory together and the share of the computer's memory that is. Above
  the list, how much memory is in use altogether. Services and programs
  without a window are listed too. It is read again every two seconds while
  the page is in front.
- **The Hardware page shows the memory really installed.** What it called
  *Installed* was only what the system can use; a laptop whose built-in
  graphics keep 2 GB showed that much too little. It now shows *Installed*,
  *Usable* and *Reserved for hardware*, and each memory module with its size,
  type and speed - on Linux without being an administrator.
- **The Hardware page is in the language of the desktop.** Its texts were
  English in every language.
- **In Arabic and Hebrew the Memory page's column titles are over their
  columns.** They stood at the other side.

#### 2026-12-29 *0.4.61*
- **The Earth card keeps its pictures and looks back at them.** Every picture
  the card shows is kept on the computer, and under the picture is a slider over
  the past ones and a play button that shows them as a film. *Pictures ▸ Past
  pictures* chooses how far back: the last day, the last week (the default) or
  the last month. The pictures are collected all the time the desktop runs, also
  while the board is hidden, and the newest one from before is there at once
  when the desktop starts.
- **The past pictures as a movie file.** The film button beside the slider
  writes the chosen time as a WebM - or MP4, MKV, MOV or AVI, by the name given in the
  dialog - with a line under each picture that says when it was taken and by whom.
  It is written in the background, with its progress on the card.
- A satellite's pictures are kept for a week, and one in three hours for a month
  (`EarthArchive`); that is about 80 MB for a view fetched every half hour.
- On the first board the Earth card is a little taller, for the slider.

#### 2026-12-28 *0.4.60*
- **A window for the clock's settings.** A right click on the toolbar's clock
  opens it instead of a menu of five types: a large live preview, eleven designs
  as small clocks that run, the seconds on or off, 24 or 12 hours or as the
  regional format has it, the **name of the day** (*Mo* or *Monday*) and the
  date in three ways. Changes show on the bar at once; the clock panel has a
  button to it, and its face takes the bar's design. The type chosen before is
  taken over.
- **The dials on every bar.** On a toolbar along the top or the bottom, in the
  dock layout's strip and in the panel the clock can be a dial too, with the day
  and the date beside it; before, it was figures there.
- **The clock card on the widget board** has the new designs and can hide its
  seconds.
- **The wallpaper can be one of ULTRA OS's by its name** (`"wallpaper":
  "ULTRA OS H"`), so the choice still holds after an update moved the files.
  UOS-Settings offers the three as pictures.
- *Info bar icons...*, *Battery warnings...* and the Apps window's settings
  button open the new pages of UOS-Settings.
- **Sticker board: a category's header is its name alone.** The number of its
  entries in brackets after the name - *Docs (1)* - is gone, in every design and
  on the buttons of the dialog that asks for a category when something is
  pasted.
- **UltraToDo opens as a board.** Its button on the organiser shows the tasks
  over the whole space between the bars, as the Sticker board and the widgets,
  and hides them again; one board shows at a time, and the board follows when
  the bars move. On a second monitor it opens on the monitor whose button was
  clicked. It keeps off the taskbar and Alt+Tab, as the other boards do.

#### 2026-12-27 *0.4.59*
- **News feeds of every country.** *Add widget ▸ News*, the plus and the pencil on
  a news card now open a list of over 850 news feeds instead of an empty address
  field. Your own country and language are at its top; below them are all
  countries, by part of the world, and the feeds by language, over ninety of
  them. *Other address...* at the end of the list takes any other RSS or Atom
  feed, as before.
- **The widget board starts full.** A board opened for the first time is laid
  out in columns for the screen it is on: a clock, the weather, the news, CO₂ in
  the air, the memory, the air quality, exchange rates, the Earth over Asia and
  Australia, five shares and ULTRA OS News; stock indexes, commodities and the
  system monitor join them where there is room. A full-HD screen shows all ten
  without scrolling. A board that has been used stays as it is.
- **Its news are in your language.** The feed on a new board is one of the
  reader's language, from their country where there is one (tagesschau in
  Germany, ORF in Austria), in place of the BBC's for everybody.
- **The board's buttons are pictures:** a round green plus to add a widget, then
  refresh, arrange and close, each with its words in the tooltip.
- **More than one place for the weather.** The weather card has a map pin to
  choose the place, searched for on the card itself, and a round plus that adds a
  card for another place beside it. The air quality card has the map pin too.
- **Five more clocks.** The palette on the clock card offers a station clock, a
  minimal one, Roman numerals, a digital one and rings beside the classic dial.
- **News cards show the headlines with their text at first,** and *Add feed* is a
  round plus.
- **The corner that sizes a card shows the diagonal pointer,** everywhere a press
  sizes the card.
- **The board stays where it was scrolled to** when a card's contents change, and
  a field being typed in keeps the keys: both were lost each time a reading
  arrived. A card added to a board with places of its own gets the height its
  contents need, in line with the column it is put in, and is scrolled to.
- **Internet radio on the widget board.** *Add widget ▸ Radio* lists the stations
  of your country, the most listened to first; click one and it plays, with the
  song or the programme under its name. The globe lists another country's
  stations or the ones in a language, the magnifier finds one by its name all over
  the world or plays the address of a stream. The card has its own volume, and
  the radio goes on playing when the board is closed. The stations come from
  Radio Browser, a free directory; the ones that send MP3 are listed.

#### 2026-12-26 *0.4.58*
- **A widget for exchange rates, with a converter.** *Add widget ▸ Exchange
  rates* shows what the currency of your region is worth in US dollars, euros,
  British pounds, Swiss francs, Japanese yen and Chinese yuan, with the day's
  change, as *Values* or as *Graphs* of the last month. Type an amount at the top
  of the card and every line shows it in its currency as you type; the button
  beside it chooses the currency to convert from. *Currencies* on the card ticks
  others from 44, by region, or takes any other by its three-letter code. The
  rates are Yahoo Finance's, delayed; the graphs' past days are the European
  Central Bank's official rates for the thirty currencies it sets one for, and
  other central banks', put together by Frankfurter, for the rest.
- **Cryptocurrencies on the exchange rates widget.** Bitcoin, Ethereum and
  eighteen others are on the same lists: any amount in them or out of them, and
  the last month as a graph, weekends included.
- **Small prices are readable.** A share, coin or index below 1 showed as `0.05`
  or `0.00` on the share prices and stock indexes widgets; it has four figures
  now (`0.05022`), and the numbers beside a graph as many decimals as they need.
- **Share prices: a currency pair's change is the day's.** A pair such as
  `EURUSD=X` on a share prices card showed its change over two days.

#### 2026-12-26 *0.4.57*
- **The System monitor widget shows the network's speed on Windows.** Its
  network line stayed at 0 B/s in both directions whatever was downloaded.
- **With a VPN on, the network's speed is no longer shown twice as high.**
  The same data passes through the VPN and through the network card under it,
  and the System monitor widget added both up. It counts the real network
  cards now, on every system; a bridge, a virtual machine's switch or a
  container's network is not counted on top either.
- **The network's speed is measured over the time that passed.** It was
  worked out for two seconds, but reading the devices takes time as well, so
  the speed shown was too high the longer that took.

#### 2026-12-25 *0.4.56*
- **A widget for commodity prices.** *Add widget ▸ Commodities* shows gold,
  silver, platinum, copper and crude oil (WTI and Brent), each with the unit its
  price is for and the day's change, as *Values* or as *Graphs* of the last
  month. *Commodities* on the card ticks others: palladium, aluminium, natural
  gas, wheat, corn, soybeans, coffee, sugar and cotton. The prices are futures
  from Yahoo Finance, delayed.
- **A widget with pictures of the Earth from space.** *Add widget ▸ Earth* shows
  how much warmer or colder the sea is than usual, in which El Niño and La Niña
  can be seen, with the scale of its colours. *Pictures* on the card switches to
  a day's rain and snow, the whole Earth, or the weather satellites' pictures of
  the Americas, of Europe and Africa - as a map or as a globe -, of Europe alone
  with its coastlines, of India and the Middle East and of Asia and Australia,
  new every ten or fifteen minutes, and opens a larger one in the browser. The pictures are NASA's,
  EUMETSAT's and the Japan Meteorological Agency's.
- **The live Earth as the desktop's background.** *Live Earth* on the
  wallpaper's right-click menu, or in UOS-Settings ▸ Desktop, shows one of these
  pictures in place of the wallpaper and keeps it new: every 10 minutes to once a
  day, in the screen's own resolution or, for a smaller download, half of it. The
  last picture is kept, so it is there at the next start and without a network. A
  line in the corner says when it was taken and by whom. Europe and Africa
  as a globe, sharp on a 4K screen too, and Asia and Australia are the round
  Earth, whole, in the middle of a black screen.
- **The wallpaper can fill the screen, show whole or be stretched.** *Wallpaper
  size* on the same menu and in UOS-Settings; until now every picture filled the
  screen with its edges cut off, which stays the default.
- **A widget for the CO₂ in the air.** *Add widget ▸ CO₂ in the air* shows the
  worldwide level of the day from NOAA, how much it rose in one and in ten
  years, since 1880 and since before industry, and a graph: every year since
  1880 - from ice cores up to 1958, measured in the air after that - or the last
  ten years with and without the ups and downs of the seasons.
- **Widgets: long texts are drawn smaller instead of being cut.** A name, a
  price or a button's caption that is too long for its place on a card, as in
  French or Turkish, stays readable to its end. On a narrow card two buttons
  with long names go one under the other, and *Stocks* shows the change under
  the price: it hid the share's symbol there.
- **The news card shows the logo of its website** at the top, beside the feed's
  name and the site's, and is easier to tell from the next one.
- **Three ways to show the headlines**, chosen with icons at the bottom of a news
  card: short ones of at most two lines, as until now, whole ones, or whole ones
  with the text under them. Each card keeps its own.
- **Add feed on a news card puts another one beside it**, open for the address of
  its feed. The address of a card is changed with the pencil; the button for it
  was *Feed*.
- **A card is removed from the widget board with a wastebasket** in place of the
  word *Remove*.
- **A widget for stock indexes, as values or as graphs.** *Add widget ▸ Stock
  indexes* puts a card on the widget board with S&P 500, Nasdaq Composite,
  DAX, FTSE 100 and Nikkei 225. *Values* shows each one's level and the day's
  change; *Graphs* adds the last month as a line under each, with the change
  over that month, and a day's close where the mouse points. The card
  remembers which is chosen.
  - *Indexes* on the card ticks 27 of the best-known indexes by region, and
    *Other symbols...* takes any other as Yahoo Finance writes it.
  - A wider card shows the indexes side by side.
- **The day's change is reckoned against the day before**, for shares too,
  when Yahoo Finance lists the running day twice - its row so far and the
  live price: the price was compared with the same day then. Also when it
  has no close yet for a day that is over, as for hours after Tokyo, Hong Kong
  or Seoul close: the change covered two days then.

#### 2026-12-25 *0.4.55*
- **The Sticker board, the notes and the widget board show one at a time.** A
  click on one of their buttons opened it and left the others open too, one
  covering the other with both buttons pressed. Opening one now closes the one
  that was open, and its button comes up - also when it is opened from a
  right-click menu, the weather panel or by dropping a file on the wallpaper.
  Nothing on the boards is lost; a click on their button shows them again.
- With bars on several screens, the notes button is pressed on all of them
  while the notes show, as the other two already were.
- **The wallpaper answers while the notes show.** With *Notes on the wallpaper*
  on, a right click on the wallpaper opened no menu, a file dropped on it went
  nowhere, and the desktop icons could not be clicked: the notes took
  everything over the whole wallpaper, not only where a note is.

#### 2026-12-24 *0.4.54*
- **Paste onto the Sticker board.** Ctrl+V (Cmd+V, Shift+Insert) on the board
  asks for the category: "Select the category you want to paste the content
  to.", small previews of the content - the first page of a PDF or a Word
  document, a spreadsheet's cells, a deck's first slide, a picture, the first
  lines of a text - and the categories as buttons that look like their headers
  on the board. *+ Add category* there puts it into a new one. *Paste here* on
  a category's right-click menu pastes without the question.
  - Copied files become cards. A copied picture is kept as a file of the
    board's own and goes to the trash with its card. A text becomes a note, its
    first line the title.
- **"+ Add card" opens a dialog** with a title, a text, a priority, a due date,
  a person and tags - and files: drag them onto the marked area, choose them
  with **Add file**, or paste them. Pasting works anywhere in the dialog, for
  files, pictures and text. Several files become a card each.
- **Edit** on a card's right-click menu opens the same dialog; a double-click on
  a note does too. A file's card can now have a title and a text of its own.
- A note shows the first lines of its text on its card.
- A document's page on a card is as large as a PDF's, not smaller.

#### 2026-12-24 *0.4.53*
- **Every screen has its own bars.** Until now the taskbar and the toolbar
  were on the main monitor only, and the others showed the wallpaper. Each
  screen now has its own layout, and its taskbar and toolbar are shown or not
  and lie on any of the four edges (`screens`, `taskbarShown`,
  `toolbarShown`, `toolbarEdge`, and `right` for `taskbarEdge` and `--edge`).
  All bars show the same badges and icons; what is clicked opens on the
  screen it was clicked on. *Desktop layout* and *Taskbar
  position* on the right-click menus change the screen they are opened on.
  A screen that is not chosen shows the wallpaper alone, as before.
- **The application used last is first on the taskbar**: on top of a vertical
  bar, on the right of a horizontal one, or at the other end
  (`appOrderVertical`, `appOrderHorizontal`). The buttons keep their places
  while the pointer is on them. With `appOrder` `manual` they stay where they
  are dragged, as before.
- **A taskbar can show only its own screen's applications** (`appsShown`
  `screen`): each has the applications with a window on its screen, and a
  window moved to another screen takes its button along. By default every
  taskbar shows all applications.
- The layout *Taskbar and right bar* is called *Taskbar and toolbar*, as both
  bars can now lie on any edge.
- The panel layout can be on the right edge, and the dock layout without its
  dock or without its strip.
- *Taskbar position* on the settings button's menu is offered only where the
  taskbar has an edge to choose, as on the other menus.
- After the bars were rebuilt with many running applications, their buttons
  kept the size of the bar before until the next window opened or closed.
- **The Upload and Download icons are gone from the info panel**, and with
  them the panel layout's row with the two speeds and the traffic panel they
  opened. On Windows they never showed anything, as no traffic is read there.
  UltraNetMonitor (a click on Internet / LAN) shows the network in detail.

#### 2026-12-24 *0.4.52*
- **A Memory card on the widget board** (**Add widget ▸ Memory**): what the
  memory is used for, as three lines over the last two minutes -
  applications, the system, and the cache of files kept in memory - each a
  share of all the memory in the machine. Under the graph each has its amount
  and its share, with what is unused. It updates every three seconds, on
  Linux, Windows and macOS.
- **The System monitor's memory figure is applications and system together**,
  so it is the same number as on the Memory card. Before, it was what the
  system did not call available, which could differ a little - most on a
  Mac.
- **Add widget**'s tooltip no longer lists the kinds of card; the menu does.

#### 2026-12-18 *0.4.51*
- **A program's unread messages show on its taskbar button.** The number
  ChatCube or Telegram puts on its icon for a panel (on Linux the Unity
  launcher API that KDE Plasma and Dash to Dock show), or publishes as a
  desktop notice (ChatCube and UltraMail, also on Windows), is now drawn in
  red on its running button. The count of an application's windows, shown
  when it has several, is grey now, so the two are told apart; the
  program's number takes its place while there is one. A count published
  as a total of other programs' counts - UltraNotifications' unread
  notifications - stays on the bell alone and never shows on its publisher's
  button, since those programs already show their own numbers.
- **A pinned program's number is on its pin** while it has no running
  button - ChatCube with only its tray icon left still shows its unread
  messages.
- **A Chat item on the info panel**, beside Email, where ChatCube is
  installed: its unread messages as a count, a click opens it. It can be
  switched off like the others (UOS-Settings > Desktop > Info bar).

#### 2026-12-17 *0.4.50*
- **The Task Manager and the Applications window open on the desktop's
  monitor.** The Task Manager had no position and opened where the system
  put it; the Applications window was measured and centred on whichever
  monitor the new window first landed on - the one at the screen's origin,
  not always the desktop's.

#### 2026-12-16 *0.4.49*
- **ULTRA OS News: a pinned post's cover.** When the team gives a pinned
  post a cover picture, the *ULTRA OS News* card shows it small beside the
  post's title (a click on it opens the post like the title). The cover's
  small file comes with the news, for the first three pinned posts
  (`NewsItem::image`, fetched by `FetchUltraNews`).
- **ULTRA OS News on the widget board.** A new card, *ULTRA OS News*
  (first under **Add widget**, and on a new desktop's first board), shows
  the project's own posts - a release, an update, a security notice, an
  event - as the ULTRA OS team publishes them on the store's server
  (`https://store.ultraos.eu/news/v1/posts`, `Server/UltraStorePortal`,
  *ULTRA OS News*). Each post shows its category and day in a small line
  over its title - a security notice in red, a release in green, an update
  in blue, an event in purple - pinned posts first; a click on a title opens
  the post in the browser and *All news* the news page. It is read with the
  other cards every `refreshMinutes`, through the same cache
  (`UltraDesktopWidgetHub::UltraNews`, `FetchUltraNews`, `ParseUltraNews`).

#### 2026-12-16 *0.4.48*
- **Clipboard panel: tidier entries.** The line under an entry's title no
  longer names the program it was copied from. A picture is titled *Image* in
  your language, and the line under it says *Dimensions 1200 × 730 pixels*.
  Needs the framework's clipboard rows of the same release.

#### 2026-12-16 *0.4.47*
- **The panel's *Pinned* caption keeps its own translation.** The word moved
  into the shared set for the file dialog's pinned places, where it names
  the state of one item; over the taskbar's pinned applications it then read
  in the singular (Spanish *Fijado*, French *Épinglé*) and every language's
  own entry for it had become a stale key that failed the catalogue check on
  `main`. The caption has an entry of its own now (`applications|Pinned`),
  with the plural each language had: *Fijadas*, *Épinglées*, *Angeheftet*.

#### 2026-12-16 *0.4.46*
- **A number on a bar's icon is no longer cut off.** The unread counts on
  the mail and notification icons ran past the bar's edge once they were
  wider than a round badge - "99+" showed as "99" and half a plus - while
  the battery's "100" and the keyboard's "DEU" stayed inside, because only
  those two had been told to. Every badge of every bar now widens towards
  its icon's middle (`UltraCanvasToolbar::SetItemBadgeGrowInward`): the
  mail, notification and USB counts and the taskbar's window counts too.
- **The ULTRA OS app suite group lists eleven more applications.** UltraMail,
  ChatCube, UltraViewer, UltraAuthenticator, UltraNotifications,
  UltraPassword, SmartHome Center, UltraTexter (also where its program is
  `Texter`), UltraAccount, UltraFeedback and the UltraCanvas demo join
  UltraFiler, UltraOffice, UltraPaint, ArtCreator, UltraVideo,
  UltraClipboard, UltraToDo, UltraSnip, UltraStore and UltraAI, after them
  and in that order. UltraFeedback Admin is not taken for UltraFeedback.
- **Recent no longer repeats the suite's applications.** While the ULTRA OS
  app suite group stands below *Recently used apps*, an application of the
  suite started lately is left out of Recent - it stood twice, one row
  apart - and its place goes to the application started before it, so
  Recent still shows as many as *Recent shows* says. Where the suite's
  group is not shown, Recent lists them as before.
- **The desktop's own texts are translated in all 30 languages.** About 215
  texts were English in every language but German (which lacked about 120):
  the widget board and its cards - weather conditions, air quality, pollen,
  share prices, the system monitor - the weather and network traffic panels,
  the desktop layouts' names, and the Apps window's properties window, start
  options and messages. Drafted per language against the catalogue's terms
  and read a second time by an independent reader.
- **German: the Apps window is *Apps-Fenster* everywhere.** Four of its
  menu and message texts called it *Anwendungsfenster*, the word the desktop
  also uses for any application's window.

#### 2026-12-16 *0.4.45*
- **Instead of Explorer, Windows Settings and the other Microsoft Store apps
  open on Windows 11** - the shell guard starts Windows' ShellAppRuntime
  before UltraDesktop (framework changelog, *UltraCanvasShellGuard: Microsoft
  Store applications*). The manual and the README said Applications >
  Settings worked everywhere; they now say what holds: Windows 11 with the
  host, a plain background in those apps, and on Windows 10 the Control Panel
  or UltraDesktop beside Explorer.
- **Instead of Explorer on Windows 10, UltraDesktop no longer offers what
  opens nothing:** *Display settings...* on the wallpaper's menu and *System
  settings* on the Wi-Fi and Bluetooth panels are left out there (framework
  changelog, *the links into Settings are no longer offered where Settings
  cannot open*).
- **Instead of Explorer on Windows 10, a Store app chosen in Applications
  says why it could not start** instead of seeming to start and showing
  nothing; packaged desktop programs such as Windows Terminal start as ever
  (framework changelog, *a Store application that nobody would draw is not
  started*).
- **Instead of Explorer is offered on Windows 11 only.** On Windows 10
  Windows' own Settings, Windows Security and the other Microsoft Store apps
  would not open without Explorer, so the settings button's menu has *Use
  instead of Explorer...* there, which says why, in place of the switch, and
  `UltraDesktop --use-instead-of-explorer` prints the reason and changes
  nothing. *Use as the Windows desktop (beside Explorer)* is the Windows 10
  way. A Windows 10 account an earlier version switched keeps running instead
  of Explorer until it is changed (framework changelog, *a desktop instead of
  Explorer is offered only where Store applications still open*).

#### 2026-12-16 *0.4.44*
- **The tools and UltraFiler show their applications' own icons.** The
  Sticker board, the notes, the widget board, UltraClipboard, Snip and
  UltraToDo buttons under the desktop numbers, and UltraFiler among the
  pins, now show each application's own icon in its colours
  (`media/appicon/`) instead of a white line glyph. While the clipboard
  history's recording is paused, the clipboard button still turns to the
  crossed-out glyph, so the pause stays visible.
- **UltraFiler's windows are on its pinned button, not on the running
  bar.** An open UltraFiler window no longer adds a button among the
  running applications. The pinned UltraFiler button takes its place: with
  no window open a click starts UltraFiler, with one it brings it up - or
  minimises it, when it already has the focus - and with several it opens
  the list of them. The button is highlighted while an UltraFiler window has
  the focus and shows the number of windows when there are several. Its
  right-click menu has **New window**, the open windows, **Minimize all**
  and **Close**. A file manager other than UltraFiler, chosen in the
  settings, keeps the folder glyph, and its windows stay on the running bar.
- **The tools on the right bar sort themselves by use.** The Sticker board,
  the notes, the widget board, UltraClipboard, Snip and UltraToDo buttons
  under the desktop numbers now move up as they are used more often, so the
  ones you reach for most end up first. A click counts as a use (a board's
  toggle when it opens the board, not when it closes it). A tool passes the
  one above it only once it has been used clearly more often - more than
  that one's count and a tenth of it, at least one more - so two tools used
  about as often do not swap places at every click. The buttons change
  places only after the pointer has been off them for a moment, never under
  it. The counts are kept in the settings (`toolUses`) and all halve once
  they add up past 1,000, so the order follows what you use now. **Tools
  ordered by use** on the wallpaper's right-click menu, or *Tool order* in
  UOS-Settings, switches back to the usual fixed order (`toolOrder`).

#### 2026-12-14 *0.4.43*
- **Widget cards are moved and sized by hand.** Drag a card on the widget
  board by its title (or anywhere on it that is not a button, a headline or a
  field) to put it where you want it: from the first drag on, every card keeps
  its own place, and a card added later goes to the first free spot. The grip
  in a card's bottom-right corner sizes it - what it shows is laid out again
  for the new width, and a card given a height scrolls what does not fit: a
  taller news card lists up to 30 headlines, a taller weather card the whole
  week, a taller clock is larger. A double click on the grip gives the card
  its standard size back, and **Arrange** in the board's bar puts the cards
  back in rows at the sizes they have. A card follows the mouse while it is
  dragged and settles on a 16-pixel grid - the gap between the cards - when
  it is let go, so cards line up and keep even gaps (a card made twice as
  wide is as wide as two side by side); hold **Shift** as you let go to keep
  it exactly where you dropped it. The standard card is 336 pixels wide (was 340), a
  whole number of grid steps. Places and sizes are kept in the
  settings (`x`, `y`, `width`, `height` on each of `widgets.board`).

#### 2026-12-14 *0.4.42*
- **The Apps window's display switch is three icons, and Cards comes first.**
  The switch at the window's top left shows an icon for each display -
  Cards, Group boxes, Tree - in place of their names, and each icon names
  its display in a tooltip. Cards is the first and, for a new settings
  file, the default display.
- **A settings button in the Apps window.** The gear at the right end of the
  search row opens UOS-Settings on *Launcher > Display*.
- **The cards' look is a choice.** *Card style* shows a split category's
  sub-categories side by side under their names (Classic, as before) or
  each in a box of its own, a little lighter than the window, with its name
  small and centred on top. *Card headings* sets the size of a category's name on its
  card; it is smaller by default now (13 px, was 16 px). An open Apps window
  follows a change at once.
- **Drag applications into the Apps window.** A program, a shortcut, a desktop
  entry or a macOS application dropped on the window from a file manager or
  the desktop is added to it - dropped on a category's card, into that
  category. Anything else dropped is named in the status line and left out.
- **Remove from Apps window** in an application's right-click menu (or the
  Delete key on a tile): an added application is let go of, an installed one
  is hidden - it stays installed, and UOS-Settings shows it again. Moving an
  application to another category still works by dragging it onto the
  category, or with *Move to*.
- **Properties** in the same menu: what the application is and where it is
  defined (its program, shortcut or desktop entry, the command, the folder it
  starts in, its categories), *Open file location*, and how it starts - *Run
  as administrator* and, on Windows, *Run this program in compatibility mode
  for* Windows 95 to Windows 8. Every start from the window uses the choice;
  *Run as administrator* is in the menu too, for one start.

#### 2026-12-14 *0.4.41*
- **A click on the taskbar brings the application forward again, and its
  button no longer follows the mouse.** A taskbar button brings its
  application forward as it is pressed. That window often came up under the
  pointer, so the button's release went to it, and the bar still held the
  press. The next time the mouse came onto the bar, the bar took that press
  for a drag. The application's button followed the pointer, and while it
  did, every later click on the taskbar and on the organiser bar was taken
  as the drag's end. Applications seemed not to come forward, except through
  Alt+Tab. The bar now ends the press as soon as the mouse moves with no
  button held, or at the next press (framework: `UltraCanvasToolbar`,
  `UCEvent::heldButtons`). A taskbar window button now acts when the mouse
  button is released, as Windows' own taskbar does, so the window comes up
  after the click is over and dragging a button switches nothing
  (`UltraCanvasButton::SetToggleOnRelease`).
- **One desktop per user.** A second start of UltraDesktop - the sign-in's
  and one from a menu or a terminal, or an old build still running after an
  update - now quits, and a newer build takes over from an older one. With
  two desktops, each kept a full-screen window at the bottom of the stack and
  ran its own taskbar. A click on one lifted the other into view, with
  slightly different bars, and the two took the foreground from each other.
- **Alt+Tab shows an overview of the open windows.** Where UltraDesktop owns
  the session (on Linux, and on Windows instead of Explorer), Alt+Tab opens
  every window of the virtual desktop in view as a tile in the middle of the
  screen: the window's picture (live on Windows), its icon and its title,
  the most recently used first. Tab moves on while Alt is held (Shift+Tab
  and the arrow keys go back), and letting go of Alt brings the chosen window
  forward. Enter and a click on a tile do the same; Escape and a click
  elsewhere change nothing. Where the window manager keeps Alt+Tab for
  itself, its own switcher stays.

#### 2026-12-14 *0.4.40*
- The widget board keeps its cards' rows together at the top: with a few
  cards on a tall board, the empty height was shared out among the rows,
  opening gaps between them.

#### 2026-12-13 *0.4.39*
- **A notification shows the icon of the application that sent it.** The
  toast in the top-right corner had the application's name, but its icon
  only when the notification named an image file - so a notification from
  most applications, and a tray icon's balloon, came without one. Every
  toast now has the sending application's icon before its name; a balloon
  shows the tray icon's own picture.

#### 2026-12-13 *0.4.38*
- **On a Mac with two displays the desktop stays one window.** The desktop
  module lists the Mac's displays now (it listed none), and UltraDesktop
  covers every monitor but its own with a wallpaper window - which is an
  ordinary window on macOS, where UltraDesktop runs as a program on the
  system's desktop. The wallpaper windows are opened only where the desktop
  module has a backend (X11, Wayland, Windows, Android's desktop mode); on a
  Mac the second display is left to macOS, as before.
- On a Mac the desktop knows the main display's size now: its panels stay
  on that display, and the info panel takes its compact form on a display
  under 960 points high.
- On a Mac a display whose size changes (another resolution, another main
  display) leaves the desktop's window where it is. Knowing the size, the
  desktop would have opened a new window for it and closed the one in use,
  as it does where it covers a monitor; it only measures its panels and
  notices anew there.

#### 2026-12-12 *0.4.37*
- **The Apps window's application names are no longer bold.** Every tile
  had its name in bold, like the headings of the categories and
  sub-categories above them, so a window full of applications read as all
  headings. The names are in the regular weight now; the headings stay bold.
- **The Apps window's icons stand in one grid.** In a category split into
  its sub-categories each sub-category was as wide as its own content - at
  least 140 px, for its heading - and 12 px from the next, so the icons of
  one line stood between those of the line above: *Calendar*, *Databases*
  and *Finance* at one set of places, *Planning* and *Presentations* under
  them at another. A sub-category now takes the columns of one grid its
  tiles stand in, and the next one beside it starts on a column again
  (`UltraDesktopAppStarter::AddSections`, `TileGrid`). Its heading has those
  columns and the gap after them; a longer one ends in "…" as before, and
  its tooltip now has it whole.
  - The group boxes share their columns across the window: a box across it
    (*Recently used apps*, the *ULTRA OS app suite*) holds twice the columns
    of one of two side by side, at the same places, so an icon up there
    stands over the icons of the two boxes under it. Between two tiles is
    what lies between the last tile of the left box and the first of the
    right one, and the tiles take the width that leaves (104 px at least),
    so a box is filled to its right edge rather than ending in a strip too
    narrow for one more tile.
  - The group boxes' tiles follow the window's width, so any change of it
    lays them out again; the cards' still only when a line holds another
    number of tiles.
  - The width of a line was reckoned 16 px too wide - the scrolling area's
    own scrollbar track was not counted - so a line could be given one tile
    more than it held, which then went to the next line. It is counted now
    (`PageWidthOf`).
  - The cards and the group boxes reach to the scrollbar. Each kept 16 px
    free at its right "for the scrollbar", which the scrolling area already
    keeps clear of them itself, so a strip of nothing as wide as a second
    scrollbar stood beside the first. They stop 6 px short of it now, enough
    for their own right edge to show (`kScrollbarGap`), and a line has the
    10 px more.
- **The plate behind an icon is a choice, and off to begin with.** Each icon
  stood on a light rounded square - white in the light look. It stands
  alone now unless *App icons: On a background plate* is ticked in
  UOS-Settings > Launcher > Display (`appsIconPlate` in the desktop's
  settings, `Hooks::iconPlate`). The icon is in the same place either way.
- **What UOS-Settings changes about the Apps window reaches a running
  desktop.** The desktop took the taskbar, the wallpaper, the widgets and
  the rest from the settings file within a second, but not the Apps
  window's display, its *Sub-categories* or *Recent shows*: it kept its own
  and wrote them back over the choice with its next save, so the three
  fields only worked while no desktop ran. They, and the plate, are taken
  over now, and an open Apps window is built again with them
  (`UltraDesktopWindow::CheckSettingsFile`, `UltraDesktopAppStarter::
  SetOptions`).
- **The bar's ULTRA OS button shows the logo with its lettering.** The
  settings button at the head of the taskbar (the dock layout's strip, the
  panel layout's header) showed the emblem alone; it now shows the emblem
  with "ULTRA OS" under it - white "ULTRA" and red "OS" on a dark bar, dark
  "ULTRA" and dark red "OS" on a light one (`ultraos-logo-text-dark.png`,
  `ultraos-logo-text-light.png` in `media/icons/desktop/`). The button uses
  the whole width of a vertical bar and the height of a horizontal one, and
  the lettering's strokes are drawn heavier than in the full-size logo, so
  that it can still be read at the bar's size.
- **The desktop warns when the battery runs low.** The battery's icon
  turned red below 25 % and that was all: nothing said so, and UOS-Settings'
  Info bar page promised a warning that did not exist. When the battery, not
  charging, has fallen to 25 % a notification now says "Battery low: 25%"
  with what to do and a *Battery details...* button; at 5 % a second,
  "Battery almost empty: 5%", takes its place with the red stripe of a
  critical notification and stays until it is closed or the battery
  charges. Each comes once in a discharge, also with the battery's icon
  hidden. The battery panel says the same while the battery is at a
  warning level.
- **The two warning levels can be chosen.** UOS-Settings > Desktop has
  *First battery warning* and *Second battery warning*, each at one of a few
  levels or *Off* (`batteryLowPercent`, `batteryCriticalPercent` in
  `desktop.json`); *Battery warnings...* on the battery's right-click menu
  opens the page, and a running desktop follows a change at once. The
  battery's icon is red from the first level down - at 25 % itself, where it
  was red only below it.
- **The Bluetooth panel's device rows show their whole info line.** A
  device's kind and battery ("Headphones · battery 80%") shared the row
  with *Disconnect* and *Remove* and were cut off where the buttons began,
  as the Wi-Fi panel's were. The line now stands under the name and the
  buttons at the row's whole width; both panels build their rows from one
  place (`MakePanelRow`, `UltraDesktopPanelRow`).
- **A Bluetooth change that fails says so in a warning dialog.** A device
  that did not pair or connect, Bluetooth that did not switch, a search that
  did not start: the reason stood only in the small line at the foot of the
  panel. It now comes in a warning dialog over the panel, which stays open
  under it, or over the desktop when the panel has closed meanwhile
  (`UltraDesktopPopupPanel::Warn`, which the Wi-Fi panel uses too). A
  pairing the person refuses in the panel's own prompt raises none.
- **The status line of the Wi-Fi and Bluetooth panels is no longer cut
  after two lines.** It is as tall as its text, from two lines up to five,
  and the list above gives it the room; a text longer still is also the
  line's tooltip.
- **"connecting..." in the Wi-Fi panel is translated** in every language
  the desktop has, not only in German.
- **The Bluetooth panel's row says what is being done to its device.** While
  a device is paired, connected, disconnected or removed, its info line reads
  "Keyboard · connecting..." (pairing..., disconnecting..., removing...), as
  the Wi-Fi panel's row of the network being joined does; before, only the
  status line at the foot of the panel said so. Translated in every language
  the desktop has.
- **A failed *Safely remove* says so in a warning dialog.** The USB panel
  wrote the reason only into the small line at its foot, and dropped it when
  the panel had closed before the drive answered - a drive that could not be
  unmounted then looked removed. The reason now comes in a warning dialog
  over the panel, or over the desktop when the panel has closed
  (`UltraDesktopPopupPanel::Warn`, as in the Wi-Fi and Bluetooth panels).
- **The USB panel's drive rows show their whole info line.** A drive's size
  and mount point shared the row with *Safely remove* and were cut off where
  the button began. They now stand under the name and the button at the row's
  whole width (`MakePanelRow`), the status line grows with its text from two
  lines up to five (`MakePanelMessage`), and while one drive is being removed
  the other rows' buttons are grey.
- **Wi-Fi and Bluetooth failures are in the desktop's language.** The reasons
  the panels and their warning dialogs show ("Could not join HomeNet - is the
  password right?") and a Bluetooth device's kind ("Headphones") came from
  the framework in English whatever the language; they are translated now
  (see the framework's changelog).
- **The Bluetooth panel shows a device's signal as a bar.** Where the system
  reports how strongly a device is received - BlueZ on Linux, while *Add
  device* looks for devices - the device's *Pair* or *Connect* / *Disconnect*
  button has the bar of five sections under it that a Wi-Fi network's
  button has. While any device has one every row is as tall, so the list
  stays even; with none the rows are as before.
- **The screen is dimmed and the computer suspended while nobody is at
  it.** On Linux that is the desktop's job, and where UltraDesktop was the
  only desktop in the session nobody did it. After 5 minutes without input
  the screen is now dimmed to 30 % of its brightness and lit again the
  moment the person is back; after 15 minutes on the battery the computer
  is suspended (never on mains power unless chosen). A film keeps the
  screen on: the desktop serves `org.freedesktop.ScreenSaver`, which
  browsers and players ask, and honours logind's idle inhibitors - and a
  player that only suspends or resets the X screen saver. In a Wayland
  session the idle time comes from the compositor. Beside
  another desktop's power manager, and on Windows and macOS, the system
  does this itself and the desktop leaves it alone. The three times are in
  UOS-Settings > Desktop (`idleDimMinutes`, `idleSuspendBatteryMinutes`,
  `idleSuspendMainsMinutes` in `desktop.json`).
- **Notifications wear the bars' theme.** The toasts were light also
  beside dark bars; they are dark there now, in the colours of the panels
  the bars open, and follow a change of theme.
- **The first battery warning is amber and stays.** Its stripe was the
  accent blue of any notification, and it left after 8 seconds, missed by
  whoever was not looking. It has the amber stripe of a warning now and
  stays, like the second, until it is closed or the battery charges.
- **The battery warnings and the battery panel say how long it lasts.**
  "About 40 min left." before the advice in a warning and in the panel,
  "Full in about 1 h 10 min." while the battery charges - where the system
  gives a time.
- **The info bar no longer fills up with every program's tray icon.** Where
  the desktop hosts the tray, each program that has an icon got a place on
  the bar by itself. Now only the icons the person puts there are on the
  bar; the others wait behind an **Other** button, the first of the info
  panel's icons, which opens a small panel with a row for each program
  (`UltraDesktopTrayPanel`): a click on the row is a click on the icon, a
  right click opens the program's menu, and the switch *On the bar* gives
  the icon a place of its own on the bar or takes it back (`trayOnBar` in
  `desktop.json`). No icon is on the bar to begin with; the button shows
  only while an icon waits behind it, and carries the marker of a balloon
  such a program shows where no toast draws it.
- **Tray icons on the bar stand above the services again when the Email
  icon is hidden.** A new icon was put "before Email", so without that icon
  it landed under the services, at the bar's foot. It now goes before the
  first service that is shown.
- **The organiser's icons stand closer together.** The desktops, the
  Sticker board, the notes, the widgets, UltraClipboard, Snip and UltraToDo
  were 6 px apart, the info panel's icons under them 2 px; the organiser's
  are 2 px apart too, in every layout.
- **The Wi-Fi panel asks for a password under the network's name.** *Connect*
  on a new network that needs a password opened the password field at the
  foot of the panel, under the whole list and away from the network it was
  for. The field now opens in the list, directly under that network's name,
  in one frame with it, with *Join* and *Cancel* beside it; the list
  scrolls so that it shows, and stands still while a password is typed.
- **A Wi-Fi change that fails says so in a warning dialog.** A wrong
  password, a network out of reach, Wi-Fi that did not switch on or off, a
  network that was not left or forgotten: the reason stood only in the small
  line at the foot of the panel, easy to miss, and was lost when the panel
  had been closed while the network was still being joined. It now comes in
  a warning dialog over the panel, which stays open under it
  (`UltraDesktopPopupPanel::HoldOpen`), or over the desktop when the panel
  has closed. After a wrong password the field is back under the network
  for another try.
- **A network's signal and state are no longer cut off beside its
  buttons.** The line under a network's name ("82% signal · WPA2 ·
  connected") shared the row with *Disconnect* and *Forget* and ended in
  "co…" where they began. It now has a line of its own under the name and
  the buttons, at the row's whole width, and the network being joined says
  "connecting..." there until it is joined or has failed.
- **The Wi-Fi panel shows each network's signal as a bar.** The signal stood
  only as a number in the line under the network's name ("82% signal"),
  which has to be read row by row to find the strongest network. Under each
  network's *Connect* or *Disconnect* button there is now a 4 px high bar of
  five sections, as wide as the button: one section is lit for each fifth
  of the signal's strength (up to 20 %, 40 %, 60 %, 80 %, 100 %), none without a
  signal. The number stays in the line under the name. The rows are 6 px
  taller for it.

#### 2026-12-10 *0.4.36*
- **The Apps window opens in front, and comes back when asked for again.**
  On Windows it could open behind the desktop - from the Win key, or after
  it had been closed once - and the Apps button then seemed to do nothing.
  It was shown without being raised or activated (the desktop's panels do
  both), and Windows leaves a window shown by a program it does not count
  as the foreground one where it was put. It is now raised and activated as
  it opens (`UltraDesktopAppStarter::Open`), and the Apps button or the Win
  key on an open one - minimised or under other windows - brings it back
  with the filter box ready to type in. A window the system destroyed
  without closing it no longer counts as open, so the next Apps opens a new
  one.

#### 2026-12-05 *0.4.35*
- **The Apps window has three displays: group boxes, cards and the tree.**
  A switch at the window's top left - *Group boxes*, *Cards*, *Tree* -
  changes the display, and the window remembers it (`appsDisplay` in the
  desktop's settings, the group boxes unless chosen otherwise; UOS-Settings > Desktop > *Apps
  window* sets it too). The tree beside a list, removed in 0.4.32, is back
  as it was: the group chosen, the rows opened and the scroll position kept
  while the filter is typed in, an application dragged from the list onto
  a category's row; a settings file whose old `appsView` was the tree opens
  on it. As group boxes each group is a titled box with its tiles inside:
  - *Pinned apps* - the taskbar's pins, in its order - beside *Recently used
    apps*. Pinned shows only when there are pins; either box alone takes the
    whole row. Pinning or unpinning from a tile's menu updates it at once.
  - the *ULTRA OS app suite* across the window;
  - then the categories two side by side, the two of a row as high as each
    other, the last of an odd number across its row.
  Dragging a tile onto a category's box moves the application, as on the
  cards.
- **An ULTRA OS app suite group.** UltraFiler, UltraOffice, UltraPaint,
  ArtCreator, UltraVideo, UltraClipboard, UltraToDo, UltraSnip, UltraStore
  and UltraAI - those that are installed, in that order - are a group of
  their own after Recent, in both displays. An application is recognised by
  its name or its program (`ultrastore`, `UltraAIApp.exe`), not by one of
  its actions; it stays in its own category too. Like Recent, the suite is
  no target for *Move to* or a drag.
- **A long name breaks where a person would break it.** A tile's name that
  does not fit on one line goes on two after a space, a `-`, a `.` or a
  `_`, or where a small letter meets a capital - *Ultra / Clipboard*,
  *SmartHome / Center*, *UltraNet / Monitor* - instead of in the middle of a
  word (*UltraClipboa-rd*).
- **The tiles follow the window's width.** A resize that changes how many
  tiles a line holds lays them out again at once: the suite's box takes a
  second line when its applications no longer fit on one, and gives it
  back when the window is wide again. Before, the lines were those of the
  width the window opened at, and a narrower window cut the tiles off.
- **A magnifier in the filter box** of the Apps window, before *Find an
  application…*, in the placeholder's colour - the same magnifier, at the
  same size, as UltraNotifications' *Search messages* field.
- Tested by `Tests/UltraDesktopAppCategoriesTest.cpp` (the two groups, the
  setting across a save) and `Tests/UltraDesktopAppStarterTest.cpp` (the
  boxes, their rows, the tree kept across a rebuild, the switch).

#### 2026-12-05 *0.4.34*
- **An info-bar icon's menu is titled with its name and switches it on and
  off.** A right click on Bluetooth, Wi-Fi, USB, the loudspeaker or any other
  icon of the info bar opens a menu titled with that icon's name ("USB",
  "Wi-Fi", "Loudspeaker") instead of "Info bar", with an on/off switch in the
  title - green when the icon shows, red when it is hidden. The menu stays
  open after a switch, so an icon switched off by mistake is switched back
  on at once. The switch replaces the "Hide this icon" item; the battery's
  menu has it too. A right click on the space between the icons still opens
  the "Info bar" menu.
- **Two new cards on the widget board: a system monitor and air quality.**
  - **System monitor** - how busy the processor is, how much memory is in use
    and how full the home folder's disk is, as three rings (blue, orange above
    70 %, red above 90 %); the processor's load over the last two minutes as
    a graph; the memory and the disk in figures and the network's speed in
    each direction. Read every three seconds on a worker thread, only while
    the card is on the board, and updated in place - the board is no longer
    laid out again when nothing but a card's values changed.
  - **Air quality** - at the weather's place, from Open-Meteo's air quality
    API (Copernicus CAMS, no key): the European index (or, with imperial
    units, the US one) large, in its band's colour, with its band's words;
    PM2.5, PM10, ozone and nitrogen dioxide in µg/m³, the UV index, and the
    pollen in the air now (alder, birch, grass, mugwort, olive, ragweed;
    Europe only). Fetched with the weather's refresh interval; **Place**
    chooses the place.
  - Both are in the board's **Add** menu, saved as the `system` and `air`
    kinds. German translations included. Tested by
    `Tests/UltraDesktopWidgetFeedsTest.cpp`.

#### 2026-12-04 *0.4.33*
- **The virtual desktops' numbers take less room.** On the right bar and the
  top strip each number is now 26 px along the bar instead of 40, in smaller
  figures, so the tools and the applications have more space; across the bar
  they are as wide as before, so they are as easy to hit. The panel layout's
  row of numbers is unchanged.
- **The weather beside the clock.** A small weather picture and the
  temperature now sit on the bar next to the clock (under it on the right
  bar, before it on the top strip and in the panel). A click opens the
  weather panel: the place, the reading now - picture, temperature, words,
  feels like, wind and humidity - and the next seven days, each with its
  picture, the chance of rain and the high and low. **Change** searches for
  a place by name (in the desktop's language) and offers the matches to
  choose from; °C / °F and **On the bar** are switched on the panel.
  Right-click the bar item for the same choices. The data comes from
  Open-Meteo, which needs no key; it is fetched every 30 minutes on a
  worker thread, and a failed fetch keeps the last good reading and tries
  again two minutes later.
- **A widget board.** A new button in the desktop organiser (beside the
  Sticker board's) - also *Widget board* in the desktop's menu - opens a
  board of cards over the work area:
  - **Weather** for the chosen place, as on the panel;
  - **News** - the headlines of any RSS or Atom feed (BBC World by default),
    each opening its article in the browser;
  - **Stocks** - the price and the day's change of each symbol (AAPL, MSFT,
    NVDA, SAP.DE and the S&P 500 by default), green or red, from Yahoo
    Finance, delayed;
  - **Clock** - an analog face with today written out.
  **Add widget** adds a card, each card's **Edit** changes its feed or its
  symbols, **Remove** takes it away, **Refresh** fetches everything again.
  The board, its cards, the place, the units and whether the weather shows
  on the bar are kept under `widgets` in `desktop.json`.
- Every reading is shown in the desktop language's number format, and every
  text the widgets show is translatable (`media/locale/en/UltraDesktop.json`).
- **Share prices from a second source.** Yahoo Finance's chart API is not an
  official one and may change or refuse requests, so a free Finnhub key can
  be added (UOS-Settings: *Desktop > Widgets*): prices are then asked from
  the chosen source first and from the other when it fails, and the stocks
  card says which source they came from. The key is kept encrypted in a
  vault in `Widgets/` beside `desktop.json`, never in the file; it is sent
  to Finnhub in a header, never in the address. `stocksSource` and
  `stocksKeyStamp` are new in the `widgets` settings.
- **The widgets' settings in UOS-Settings**: the place, the units, how often
  they are read and the stocks source are on the new *Desktop > Widgets*
  page, and the running desktop takes a change over within a second.
  *Widget settings...* on the weather's right-click menu and under the
  board's *Add widget* opens it.

#### 2026-12-03 *0.4.32*
- **The Apps window shows a card per category.** Each category - Recent,
  Office, Internet and the rest - is a card of its own: a coloured bar at its
  left edge, the category's name over the number of applications in it, and
  the applications to the right as tiles, each icon on a plate with the name
  under it. A category that is split shows each sub-category's heading over
  its own tiles inside the card. Dragging a tile onto another category's card
  moves the application there, as dropping it on a heading did.
- **The window fits what it shows.** It opens centred on the screen, wide
  enough for eight tiles beside a category's name and as high as its cards
  need, and keeps at least one taskbar's thickness clear on every side of
  the screen; past that the cards scroll.
- **The tree-and-list view is gone**, and with it the two view icons at the
  window's top left and the *Apps window* choice in UOS-Settings. `appsView`
  in `desktop.json` is no longer read or written.

#### 2026-12-02 *0.4.31*
- **The download and upload icons change colour while data moves**: Download
  blue, Upload orange, the bar's own white (black in the light theme) when
  nothing moves, in place of the yellow dot. The dot is still there to
  choose: *Desktop > Traffic icons* in UOS-Settings (`trafficIconColors`).
- **A traffic panel on the download and upload icons.** A click on either
  now opens a small panel instead of starting UltraNetMonitor: the download
  and upload rate now, under each how much was downloaded or uploaded in
  the time shown, and a graph of both over the last 15 minutes, 30
  minutes, 60 minutes or 2 hours - the span is chosen on the panel and
  remembered (`trafficMinutes` in `desktop.json`). The graph is drawn from
  the readings the desktop takes every two seconds, so it begins where the
  desktop started. **Network monitor...** on the panel opens UltraNetMonitor
  as the click did before. In the *One panel with labels* layout the two
  icons are one row that says both rates ("↓ 1.2 MB/s   ↑ 14 KB/s") and
  opens the same panel.

#### 2026-12-02 *0.4.30*
- **Two more layouts for the desktop**, beside the taskbar and the right
  bar. *Top strip and dock*: the ULTRA OS settings, the desktop organiser,
  the info panel and the clock on one strip along the top, and the
  Applications button, the running applications and the pins on a rounded
  dock that floats over the wallpaper's foot and grows and shrinks with what
  runs. *One panel with labels*: everything in one panel on the left that
  says what the bars' icons only show - each running application as a row
  with its window's title, Wi-Fi, Bluetooth, the loudspeaker and the battery
  as rows with their state, the desktops and the pins under headings. The
  layout is chosen in UOS-Settings (*Desktop > Layout*, with a picture of
  each) or under **Desktop layout** on the wallpaper's and the bars'
  right-click menus, and kept as `layout` (`bars`, `dock`, `panel`) in
  `desktop.json`. Maximised windows, the notifications, the window pictures
  and the panels the icons open follow the layout in use. In the two new
  layouts the clock shows the time over the date (the analog styles as the
  digital ones), and **Taskbar position** is offered only with the bars.

#### 2026-12-01 *0.4.29*
- The clipboard panel's search field shows its focus ring in the desktop's accent colour, not a fixed blue.

#### 2026-11-26 *0.4.28*
- **Five desktop texts were English in every language**: the Tasks button's
  name and its error, the UltraToDo description, "Tool applications on the
  taskbar too", and the first desktop's tooltip. All 30 languages now have
  them.

#### 2026-11-25 *0.4.27*
- **A window already open on another virtual desktop comes to the one you
  are on (Linux, X11).** With UOS-Settings, UltraClipboard, UltraSnip or
  UltraToDo open on desktop 1, *Desktop settings...* and the tool buttons did
  nothing on desktop 2: the running application asked the window manager to
  activate its window, and the manager only marked it "wants attention" on
  the desktop it was on. The window now moves to the current desktop and
  comes to the front there - the desktop's own Applications and Task Manager
  windows too. This is the framework's (`RaiseAndFocus`, see its changelog), so every
  ULTRA OS application started a second time does the same. A program that is
  not ours still decides for itself: some bring their window over, some
  switch to its desktop, some open a second window.
- **The Sticker board's button brings the board over instead of hiding it
  where nobody is looking.** With the board open on another desktop, a click
  on its button closed it there - nothing to see - and a second click opened
  it here. One click now brings it to the current desktop; the button hides
  it only when it is on the desktop you are on. Files dropped on the
  wallpaper bring it over the same way, so they are seen to land.

#### 2026-11-25 *0.4.26*
- **Instead of Explorer, minimized windows no longer appear as title bars
  along the bottom of the screen.** UltraDesktop now keeps them out of sight
  itself, every two seconds (`UltraCanvasDesktopShell::KeepMinimizedWindowsHidden`),
  as Explorer does: they are on the taskbar's buttons only, also after
  Explorer was started and ended during the session, which switched Windows
  back to parking them.
- **A tray icon no longer shows its initial beside its picture.** A program
  that adds its notification-area icon before its picture is ready got a
  button with its initial ("W" for WhatsApp); when the picture came, it was
  put beside the letter instead of in its place. Now the letter stands in
  only while there is no picture. The running applications' buttons do the
  same: an icon found after the button was made (a Store application's)
  replaces the letter, which they never did before - the letter stayed.

#### 2026-11-24 *0.4.25*
- **UltraDesktop builds without the message centre.** Its window kept the
  notification toasts' host as a member whatever the build had, so a build
  without UltraMessage (Android's, MobilePC's) did not compile; the member is
  now there only when the toasts are.
- **The loudspeaker, Wi-Fi and Bluetooth panels cut their switch labels in
  longer languages.** The mute switch was 80 px wide, so German showed
  "Stumm" for "Stummschalten" (Italian "Disattiva audio" likewise), and the
  power switches were 70 px, too narrow for Polish "Włączone". The switches
  now take the width of their text; the volume slider fills what is left.
- **Device panel buttons ran past the panel's edge in Cyrillic, Greek, Thai,
  Hindi, Japanese, Vietnamese and French.** A button's width was guessed from
  its label's length in bytes, so a Cyrillic letter counted twice and a Thai
  or Devanagari one three times: Ukrainian "Task Manager" ended at 453 px in
  a 340 px panel, and Hindi "Safely remove" pushed the USB list out with it.
  The buttons now take the width of their text.
- **The clipboard panel's "Open UltraClipboard" ran past the edge** in
  Czech, Greek, Hungarian and Romanian, beside the recording switch. The
  panel is 420 px wide instead of 386.
- **ULTRA OS's wallpapers as JPEG too.** A build that cannot read AVIF -
  Android's (MobilePC), or a desktop build without libheif - showed the
  framework's landscape instead of ULTRA OS's picture. Each picture in
  `media/images/desktop` now has a JPEG beside it, which the desktop shows
  when the AVIF cannot be read or is not there.

#### 2026-11-23 *0.4.24*
- **The taskbar's window previews show minimized windows.** Resting the
  pointer on a running application's button showed only the icon for a
  window that was minimized - LINE in the tray, say - until it had been
  opened once, because a minimized window cannot be asked to draw itself.
  On Windows the previews are now DWM's live thumbnails, which show a
  minimized window as it last looked, also one minimized before the desktop
  started, and follow a window that changes while the strip is open.
  Elsewhere a minimized window shows the last picture captured of it.

#### 2026-11-22 *0.4.23*
- **The settings button's menu has a title.** Its right-click menu opens
  under an "UltraDesktop" header, drawn on the framework's new darker header
  band, so the title is told apart from "ULTRA OS settings" below it.
- **The taskbar's application icons no longer turn black.** The pinned and
  running applications' icons, right at start-up, became black silhouettes
  once the bar was re-styled - the running group tightening its spacing when
  it filled up, or the look being refreshed. The cause was in the
  framework's toolbar (see the framework changelog); nothing changes here.
- **UltraToDo on the tool group.** The right bar's tool group (Sticker board,
  notes, clipboard, screenshot) gains an UltraToDo button
  (`media/icons/desktop/todo.svg`) that opens the task list.
- **The tool applications stay off the taskbar.** The windows of
  UltraClipboard, UltraSnip and UltraToDo are no longer listed among the
  taskbar's running applications, since each has its button on the tool
  group; `toolAppsOnTaskbar` in `desktop.json` (UOS-Settings → Desktop →
  *Tool applications*, or *Tool applications on the taskbar too* on the
  wallpaper's right-click menu) lists them there as well.
- **The organiser showed one desktop when three were set.** The window
  manager's count won over the settings', and Windows' Task View starts with
  one desktop, so a setting of 3 showed a lone "1". The organiser now shows
  at least the settings' count; clicking a desktop the manager lacks asks it
  for more (on Windows through the framework's new
  `SetVirtualDesktopCount`).
- **Desktop 1 is the wallpaper's.** Clicking button 1 switches to desktop 1;
  clicking it while already there minimises that desktop's windows so the
  wallpaper shows.

#### 2026-11-16 *0.4.22*
- **The desktop can be translated, and is, in thirty languages.** Six in
  seven of its texts were written straight into the code - every tooltip of
  the bars, the menus of the clock, battery, info bar, clipboard and
  settings button, the Wi-Fi, Bluetooth, loudspeaker, clock and clipboard
  panels, the Task Manager, the Apps window with its categories and
  sub-kinds, the sticker board, the dialogs - so the desktop showed in
  English whatever the language. They go through `Tr` / `TrF` / `TrN` now
  (415 texts where the catalogue had 61), sentences that were glued from
  fragments are whole texts with placeholders, and counted texts have their
  plural forms.
  - Label tables that kept their texts beside ids or icons carry `Tr`
    literals where they are used, so the extractor sees them: the clock
    styles, the taskbar edges (whose `Tr(choice.label)` reached no
    catalogue), the day and month names, the board designs.
  - The Apps window's categories and sub-kinds keep their English names for
    sorting and tests; `AppCategoryDisplayName`, `AppSubcategoryDisplayName`
    and `AppGroupDisplayName` (`UltraDesktopAppCategories.h`) give the
    names it shows. `StartupProgramLabel`, `StartupProgramName` and
    `InfoItemLabel` (`UltraDesktopSettings.h`) do the same for the programs
    that start with the desktop and the info bar's icons.
  - The short date on the clock takes a short month name of its own
    instead of the first three bytes of the long one, which cut a
    translated name in the middle of a letter.
  - The task list recognises the clipboard panel's window by its translated
    title too.
- **Three menu items can be translated.** "Hide this icon" and "Info bar
  icons..." on the info bar's right-click menu and "Switch back to the
  Windows desktop" were written straight into the menu; they go through
  `Tr` now and are translated in all thirty languages, in the wording
  UOS-Settings' notes quote.

#### 2026-11-15 *0.4.21*
- **The clipboard button opens UltraClipboard.** A click on the right bar's
  clipboard button shows the whole history in UltraClipboard. A copy already
  running, also one started in the background, comes forward instead of a
  second one starting. The small quick panel stays on `Super+V`, for picking
  what to paste from any window, and on the button's right-click menu as
  *Quick panel (Super+V)*, which replaces *Open UltraClipboard* there.
  Without UltraClipboard beside the desktop, the button opens the quick panel
  as before.

#### 2026-11-15 *0.4.20*
- **The Apps window keeps your place in the tiles as well.** The tree view
  stopped jumping back to the top in 0.4.19; the tiles still did, because the
  whole scrolling area was built again on every keystroke in the filter box,
  every new list of applications and every application moved. The area is
  kept now and only the tiles inside it are made again, so the view stays
  where you left it. Switching to the tree and back, or a filter that matches
  nothing, builds the page afresh as before.
- **The Apps window can be tested.** It read the machine's own `.desktop`
  files and made its own window, so nothing could drive it: `Hooks`
  gains `applications`, a list handed to the window in place of the scan
  (nothing is read from disk or kept between openings), `ShowApps` is public
  beside it, and `Window()` lets a caller reach the page's elements by their
  identifiers. `UltraDesktopAppStarterTest` uses all three to hold both views
  to keeping the chosen category, the opened categories and the scroll
  position across a rebuild; CI runs it on a virtual display.

#### 2026-11-15 *0.4.19*
- **The Apps window's category tree keeps its place while you type in the
  filter box.** Every keystroke - and every new list of applications, and
  every application moved to another category - built the window's pane again
  from nothing, tree element and all, so the category you had chosen, the
  categories you had opened and the place you had scrolled to went with the
  discarded element each time. The tree and the list beside it are now kept
  and only the tree's rows are replaced: the view stays where it was (the
  framework's `TreeRebuildScope`), the categories you opened open again, and
  the category you were looking in stays selected with its applications still
  listed. Switching to the tiles and back, or a filter that matches nothing,
  builds the pane afresh as before.

#### 2026-11-14 *0.4.18*
- **The battery icon shows the charge.** Its fill is as long as the battery
  is full, to the pixel: 10 pixels at the usual icon size (8 on a short
  screen), one per 10 %, complete only at 100 % and at least one while any
  charge is left. The level is read every 2 seconds. The icon is drawn on
  its own pixel grid, so the fill stands 1 pixel clear of the outline and no
  edge is blurred. A full battery is green inside the bar's white (in the
  light theme, dark) outline; while charging the battery is green with a
  white bolt over it; below 25 % and not charging it is red (the badge's red
  also starts at 25 % now, not 15 %). Without a battery the bar's usual
  glyph stays.
- **"100" fits on the battery's badge.** The badge, and the keyboard
  layout's ("DEU"), grows inward from the corner instead of running off the
  right edge of the screen (UltraCanvasBadge::SetGrowInward, framework).
- **The battery's percentage badge can be switched off.** *Show the
  percentage* on the battery icon's new right-click menu (beside *Battery
  details...*) or UOS-Settings > Desktop > Battery; kept as
  `batteryPercent` in `desktop.json`, on by default. Without it the icon's
  fill shows the level and the tooltip the percentage. A change in
  UOS-Settings shows within a second.
- **The desktop's own windows follow the light or dark look.** The
  Applications window (its category headings, the count, the list beside the
  tree), the Task Manager (the column header, the rows, the display and
  desktop boxes, the state icons and words), the Sticker board (its bar and
  title) and the clock panel (the clock face, its hands and ticks) take
  their colours from the look in force instead of fixed light greys, so no
  dark heading is lost on a dark window any more. A look changed while a
  window is open - from the Theme menu, UOS-Settings or the system - is
  taken at once.
- **The Sticker board stands on a dark ground in a dark look.** The light
  designs (Sticky notes, Poster, Schematic) keep their column and card
  colours, but the board's ground, the column tracks, "+ Add card" and the
  card editor are dark; the Dark design and every design in the light look
  are unchanged.
- **Sticky notes stay readable in a dark look.** A note's paper is light in
  either look, so its text, caret, grip and buttons stay dark on it.
- **The clock panel's figures** keep their green-on-black display in both
  looks.
- **Each icon of the info bar can be switched off.** A right click on the
  info panel offers *Hide this icon* (over one of its services' icons) and
  *Info bar icons...*, which opens UOS-Settings on its new *Desktop > Info
  bar* page: a tick box for Email, Notifications, Upload, Download,
  Internet / LAN, VPN, Bluetooth, Wi-Fi, USB, Keyboard, Webcam, Microphone,
  Loudspeaker, Battery, Task Manager and the other programs' tray icons. The
  battery's right-click menu has both entries too. Kept as
  `hiddenInfoItems` in `desktop.json`; a change in UOS-Settings shows within
  a second. `UltraDesktopAppCategoriesTest` checks the setting.
- **One look for every application.** The bars' Dark / Light is now the
  system look (Appearance.conf, UOS-Settings > Appearance > Look) that
  every ULTRA OS application follows: the *Theme* menu on the desktop and
  on the bars offers *Dark*, *Light* and *As the system* and switches all
  of them at once, and a look chosen in UOS-Settings or by the host turns
  the bars too. A desktop set up before keeps its colours: its own choice
  (dark unless it was light) is written to Appearance.conf once, unless a
  look was chosen there already (`lookMigrated` in `desktop.json`).
- **The RAM disc button opens UltraFiler's RAM disc.** A click has UltraFiler
  show the RAM disc, or open the *New RAM disc* dialog when there is none
  (`UltraFiler --ram-disc`), instead of opening `/dev/shm` itself, where
  UltraFiler's discs are only folders. `ramDiscPath` in `desktop.json` is now
  `"ultrafiler"` by default, on Windows and macOS too, so the button is there
  on every platform; a settings file holding the earlier default `/dev/shm`
  is read as `"ultrafiler"`. Another folder set there still opens that
  folder, and an empty value still leaves the button out. With a file
  manager other than UltraFiler the button opens it without the option.
- **Many running applications draw closer together before they scroll.**
  When the running applications no longer fit the taskbar, the gap between
  them shrinks from 6 to 2 pixels; when that is still not enough, the
  highlight around each icon shrinks from 40 to 32 pixels as well (the icon
  keeps its 24). Only then does the group scroll. With room again they go
  back to the usual spacing; the pinned and system buttons are not changed.
- **The Sticker board's hover preview opens when the pointer stops on a
  card**, after a short rest (a third of a second) instead of two seconds.
  The larger picture is made while the pointer is still on its way, so it is
  there when the pointer stops.
- **No more file-type chips on the Sticker board's cards.** A card no longer
  shows its file's extension ("pdf", "jpg") under the name; boards saved
  with one per card hide it too.
- **A PDF shows no picture on the Sticker board when the build cannot draw
  PDF pages** (no MuPDF): no icon on its card and no hover preview, rather
  than the PDF icon. With MuPDF its card and preview show the first page.

#### 2026-11-11 *0.4.17*
- **UltraSnip starts with the desktop.** It is in the *Start with the
  desktop* menu as `UltraSnip --background`, ticked by default: from the
  first sign-in the Print Screen key snips in UltraSnip instead of opening
  the Windows Snipping Tool, and the screenshot button opens at once. A
  settings file from before gets it once (`startupDefaults` 2); unticking it
  holds. `UltraDesktopAppCategoriesTest` checks both.

#### 2026-11-10 *0.4.16*
- **UltraNotifications starts with the desktop by default**, with no window,
  so the bell on the right bar counts unread notifications from the first
  sign-in instead of only after UltraNotifications was opened once. A
  desktop set up before this gets it ticked once; unticking it in *Start
  with the desktop* afterwards is kept.

#### 2026-11-09 *0.4.15*
- **The desktop has a right-click menu.** A right click on the wallpaper
  offers *Change wallpaper...* (any picture this build reads, through
  FileLoader's Open dialog), *Default wallpaper*, *Theme*, *Taskbar
  position*, *Notes on the wallpaper*, *Display settings...* - the system's
  own: Settings > Display on Windows, System Settings > Displays on macOS,
  the desktop's display tool on Linux (GNOME's or Plasma's settings,
  xfce4-display-settings, wdisplays, arandr, ...) - and *Desktop
  settings...* (UOS-Settings).
- **The bars have one too.** A right click on the taskbar or the right bar
  where the button under the pointer has no menu of its own - between the
  buttons, the Applications button, a virtual desktop, a service icon -
  moves the taskbar to the left, the top or the bottom, or changes the
  theme. The ULTRA OS settings button's menu has *Taskbar position* and
  *Theme* as submenus.
- **A light theme.** `theme` in `desktop.json` is `dark` (the default) or
  `light`: dark icons on light grey bars, the carved-in groups near white,
  the clock black on white and the ULTRA OS logo in its variant for a light
  ground. Chosen on the menus above or on UOS-Settings' Desktop page, and
  followed within a second when UOS-Settings changes it.
- **The clock is at the top of the right bar again**, above the virtual
  desktops, as it was before 0.4.10; its display types and panel are as
  they were.
- **Files can be dropped on the wallpaper.** Where they go is chosen on the
  desktop's right-click menu, *Drop files*, or on UOS-Settings' Desktop page
  (`dropFilesOn` in `desktop.json`):
  - *Drop on sticker board* (the default): into the Sticker board's
    **Unsorted** category, added when the board has none, and the board
    shows.
  - *Drop on desktop*: moved into the Desktop folder (copied from another
    drive; a taken name becomes `name (2).ext`), and the wallpaper shows the
    Desktop folder as icons - the file's thumbnail or the system's icon over
    its name. A dropped file lies where it was dropped; a double click opens
    it, a drag moves it (kept in `desktopIcons`), a right click offers
    *Open*, *Show in the file manager*, *Delete* and *Arrange icons*. A file
    another program saves to the Desktop appears within two seconds.
- **Notes on the wallpaper show again.** The notes and their "+" button were
  placed on the notes layer but never added to it, so none was drawn while
  the notes were switched on.
- **Several desktop icons at once.** Ctrl+click adds or removes an icon,
  Shift+click adds one, and a box drawn on the wallpaper selects the icons it
  touches (with Ctrl, adds them). The selected icons open, move and are
  deleted together, and *Select all* is on their menu.
- **Desktop icons can be dragged out to other programs.** Dragged over
  another program's window, the selected files continue as a native file
  drag, which a file manager, a mail or an editor takes.
- **The panels follow the light theme.** The clock, loudspeaker, Wi-Fi,
  Bluetooth, device and clipboard panels and the window pictures are near
  white with dark text in the light theme.
- **The desktop's menu works on the wallpaper while desktop icons show.**
- **The desktop icons answer the keyboard**, after a click on an icon or
  the wallpaper: Delete (after the question), Ctrl+A, Enter, and Escape,
  which clears the selection or puts a drag or a rubber band back.
- **F2 renames a desktop icon** (also *Rename* on its menu): its name
  becomes a text field with the part before the extension chosen; Enter or a
  click elsewhere renames the file, which keeps its place, and Escape keeps
  the old name. The icons are a little wider, so a name like
  `groceries.txt` is no longer cut at both ends.
- **Sticker board: the Delete key asks first, and does what the card's
  menu's *Delete* does** - a file's card moves the file to the trash, a note
  is deleted - as the Delete key does on the desktop icons. It took the card
  off the board without a question. *Remove from the board* is still on the
  menu; the note's *Delete* asks too.

#### 2026-11-09 *0.4.14*
- **The bars' menus are no longer covered by other windows.** Every context
  menu of the bars - the running and pinned applications, the clock, the
  screenshot and clipboard buttons, the tray icons - was drawn inside the
  desktop window, which is kept below every other window, so the part of a
  menu beside a bar went under whatever application was open there. Menus,
  and every other popup, now have a window of their own above everything
  (the framework's `WindowType::Popup`, see its changelog).

#### 2026-11-09 *0.4.13*
- **The bars' tooltips are no longer covered by other windows.** The bars
  live in the desktop window, which is kept below every other window, and a
  tooltip was drawn inside it: one that rose above the taskbar, or out of the
  right bar, went under whatever application was open there. Tooltips now
  have a window of their own above everything (the framework's
  `WindowType::Tooltip`, see its changelog), so every icon's tooltip is seen
  in full wherever the windows are.

#### 2026-11-06 *0.4.12*
- **Sticker board: a context menu, three card displays and a hover
  preview.** A right click on a file's card offers *Open*, *Copy* (the file
  onto the clipboard, for the file manager), *Delete* (into the trash, after
  a question), *Remove from the board* and *Move to* another category; on a
  note, *Open*, *Copy* its text and *Delete*. *Display* in the same menu shows
  the cards as *Text only*, *Thumbnail and text* (the name centred under the
  picture - the default) or *Thumbnail and text in a row*, and sets the size
  of the *Mouse hover preview*: resting the pointer on a file's card for two
  seconds opens a larger picture of it beside the card (*Small*, *Medium*,
  *Large*). Both are kept in `desktop.json` (`categoryBoard.display`,
  `categoryBoard.hoverPreview`) and follow a change UOS-Settings makes.

#### 2026-11-06 *0.4.11*
- **More can start with the desktop, unseen.** *Start with the desktop*
  (the settings button's right-click menu, UOS-Settings > Desktop) now also
  offers UltraClipboard and UltraNotifications, which start with no window
  (`--background`) and open at once when asked for, and the desktop's own
  Sticker board, whose window and file thumbnails are made in the
  background so the first click shows it at once.
- **A bell for the notifications.** The right bar has a bell that opens
  UltraNotifications, the new program that keeps every notification after
  its pop-up has gone, and shows its unread count while it runs.

#### 2026-11-06 *0.4.10*
- **The clock is at the foot of the right bar, white on black, in a
  display type of the person's choosing.** It was at the top, dark hands on
  a light grey face. A right click on it now offers *Analog clock with the
  date* (the default), *Analog clock*, *Digital clock with the date*,
  *Digital clock* and *Digital clock with seconds*; the choice is kept in the
  settings (`clockStyle`). A left click still opens the clock panel.
- **An application's windows share one taskbar button, with their
  pictures on hover.** Three Explorer windows were three buttons; now they
  are one, with a count. Resting the pointer on it opens a strip of the
  windows - icon, title and a picture of each, the active one framed, a
  minimized one shown by its icon - and a click on a picture brings that
  window forward; its × closes it. The strip opens beside the bar on the
  left, above it at the bottom and below it at the top, follows the pointer
  along the bar and does not take the keyboard focus. The button's
  right-click menu lists the windows with *Minimize all* and *Close all
  windows*. A single window behaves as before.
- **Windows: Calculator, Settings, WhatsApp and other Store applications
  show their own icon** on the taskbar instead of a letter ("A", "W"): the
  icon now comes from the application identity Windows gives the window,
  through the shell's Applications folder.
- **On Wayland the window pictures come from the compositor** where it
  offers window capture (`ext-image-copy-capture-v1`: sway 1.11, labwc,
  river, niri and others), so a covered window shows its own content.
- **The Wi-Fi icon shows a green dot while Wi-Fi is joined.** A joined
  Wi-Fi had no dot, and on Windows the icon showed the red "not joined"
  dot even while the Wi-Fi panel said "Connected to …" (the framework read
  every Wi-Fi adapter as not joined; fixed there). Red still means an
  adapter that is on but not joined; no dot, no adapter.

#### 2026-11-02 *0.4.9*
- **The wallpaper comes up from the disk cache.** The desktop's wallpaper
  is decoded and fitted to the monitor once; the fitted picture is kept in
  the framework's thumbnail disk cache as a QOI blob (framework changelog:
  `opaque-pixmaps-formats`), and the next start inflates it in 10 ms on a
  1280 × 800 monitor (75 ms at 3840 × 2160) instead of decoding and
  resizing the picture. A picture without an alpha channel is held
  without one (RGB24).

#### 2026-11-01 *0.4.8*
- **The screenshot button opens UltraSnip.** A click snips an area: UltraSnip
  freezes the screen, the area is dragged out, and the picture goes to the
  clipboard and to `Pictures/Screenshots`. The button's right-click menu
  offers *Snip a window*, *Snip the whole screen*, *Record an area* /
  *a window* / *the whole screen* (a video to `Videos/Screen Recordings`),
  *Screenshot now, to Pictures* - the plain whole-screen capture of before,
  green dot and all - and *Open UltraSnip*. `Super+Shift+S` from any window
  snips an area, as on Windows. Where UltraSnip is not installed beside the
  desktop, the click takes the plain screenshot as it did.

#### 2026-11-01 *0.4.7*
- **The desktop's default wallpaper is ULTRA OS's own picture,**
  `media/images/desktop/ULTRA OS A.avif`, where it was the framework's
  landscape. The landscape is still shown where a package lacks the picture
  or a build cannot read AVIF. A wallpaper chosen in the settings is kept.

#### 2026-11-01 *0.4.6*
- **The Apps window sorts the applications into categories, in two
  views, and opens at once.**
  - *Recent* first - the last applications started from the window or a
    taskbar pin, eight by default - then Office, Internet, Graphics, Video,
    Audio, CAD, Games, Tools and System, each from the application's
    freedesktop `Categories=`. Windows' Start-menu shortcuts, which declare
    none, are placed by their name, program and Start-menu folder, in
    English and German.
  - A category with more than eight applications (configurable) is split
    into its kinds: Web browsers, Email, Painting, Text editors …; Games
    into 3D, Retro, Board games, Adventure, Strategy and Simulation.
  - Two views, switched by the icons at the window's top left and
    remembered: tiles under category headings, as on Windows' Start, with
    long names wrapped onto up to four lines; or the categories as a tree
    beside a list of the chosen one's applications.
  - The window opens first and fills when the list has been read, on a
    thread of its own; the desktop reads the list ahead of time five seconds
    after it starts, so the window usually shows it at once.
  - About 2,400 well-known Windows, macOS and Linux applications are known
    by name (`UltraDesktopAppCatalogue`), a German Windows 11 Start menu's
    175 among them; on macOS a bundle's `LSApplicationCategoryType` counts.
  - A Windows Start-menu folder with five or more applications (MAGIX,
    Lenovo, LAV Filters) is a category of its own; Windows' own folders are
    not.
  - An application dragged onto another category - a tile onto a heading
    or the tiles under it, a list row onto a category in the tree - or
    moved with *Move to* on its menu stays there; *Back to …* returns it.
  - A click on a row of the list starts the application on the release, so
    a press can begin a drag.
  - The desktop's settings keep the history (`recentApps`), the view
    (`appsView`), the threshold (`appsSplitAbove`), Recent's count
    (`recentAppsShown`) and the moved applications (`appMoves`).

#### 2026-11-01 *0.4.5*
- **The bars' waves mirror each other and sit closer to the icons.** The
  taskbar's wave between the system group and the running applications is
  mirrored, so the dark band of running applications narrows the same way
  at both ends. Every wave now starts 4 px from the icon next to it, where
  it was 14 px away:
  - on the taskbar, from the system group's last icon and from the pinned
    group's first;
  - on the right bar, from the organiser's last icon (the screenshot
    button).
- **The ULTRA OS logo on the settings button.** The taskbar's first button
  showed a white "U" in a circle; it now shows the ULTRA OS logo in its own
  colours, and, the logo being twice as wide as high, its button is wider
  than the other items. The logo comes in two versions in
  `media/icons/desktop/`: `ultraos-logo-dark.png` for a dark ground (the one
  the bar uses) and `ultraos-logo-light.png` for a light ground.

#### 2026-11-01 *0.4.4*
- **Running applications show their own icons, in their own colours.** The
  taskbar's running-windows buttons drew every application's icon through the
  bar's white icon mask, so Firefox, Teams or a folder window showed as a flat
  white silhouette. They now draw the icon as the application ships it - as
  the pinned applications and the tray icons already did; only the bar's own
  monochrome glyphs and the letter shown for a window without an icon are
  still tinted.
- **A Wi-Fi panel.** A click on the Wi-Fi icon opens a panel beside the bar:
  Wi-Fi on a switch, the network joined, and the networks in reach with
  their signal and security. *Connect* joins a saved or open network at
  once and asks for the password of a new one; *Disconnect* leaves the
  network, *Forget* deletes its saved password, *Scan* looks again, and
  *Traffic* opens UltraNetMonitor. On Windows and macOS a button opens the
  system's own Wi-Fi settings.
- **A Bluetooth panel.** A click on the Bluetooth icon opens a panel with
  Bluetooth on a switch, *My devices* - each with *Connect* or *Disconnect*,
  *Remove*, its kind and, where the device reports it, its battery - and
  *Add device*, which looks for devices in pairing mode for a minute and
  lists them with *Pair*. A device that needs a code pairs from the panel:
  it shows the code to type on a keyboard, asks whether a phone shows the
  same number, or takes a PIN (Linux and macOS; Windows shows its own
  prompt). Windows switches Bluetooth only in its own settings, which a
  button there opens.
- **USB, keyboard, webcam, microphone and battery panels.** Their icons now
  open a small panel saying what is attached or in use - the USB devices,
  the keyboard layout and the keyboards, the cameras (from USB where this
  build lists no cameras, so a webcam shows on Windows too), the
  microphones with the default marked, the battery's charge - with a
  button on to Device Explorer or the Task Manager, instead of opening
  those programs straight away.
- **The right bar fits a short screen.** Below 960 pixels of height the
  info panel's icons are smaller, and what still does not fit folds into a
  chevron menu at the bar's foot - the least-used first (keyboard, VPN, USB,
  upload, Task Manager, ...), so the webcam's and microphone's in-use dots,
  the loudspeaker and the battery stay on the bar. The menu lists each
  folded icon with its state ("USB: 2 devices") and opens it as the icon
  would. It used to scroll, hiding the last icons until the bar was
  scrolled.
- **Safely remove a USB drive.** The USB panel lists the drives plugged in
  - stick, external disk or memory card, with its size and where it is
  mounted - each with *Safely remove*: the drive is unmounted once
  everything is written to it and powered off, and the panel says when it
  can be pulled out, or that a program still has a file open on it. The
  panel follows what is plugged in while it is open: a stick shows the
  moment it mounts, any other USB device within three seconds.
- **A phone that pairs with the computer is answered on Linux.** UltraDesktop
  is the system's Bluetooth pairing agent from the start: when a phone (or
  any device) starts a pairing, the Bluetooth panel opens by itself and asks
  whether the number matches - and a device that is not trusted and asks to
  connect is asked about too.
- **The Task Manager's window list** has a column header and shows each
  window's application icon first, its state as an icon and a word (open,
  maximized or minimized, in blue for the window in front), the display
  (monitor) it is on as a
  number in a bordered box - the column said "desktop 1" for every window,
  which was the virtual desktop, not the monitor - and the virtual desktop
  only where there is more than one. *Activate* is now *Show*, and brings a
  window that is off every display back, centred on one. *Close* brings the
  window to the front first, so a program that asks to save - ArtCreator
  with an unsaved drawing - asks where it can be seen; before, the question
  stayed behind and the close seemed to do nothing. A new *Kill task* ends a
  program at once, after asking.
- **The Sticker board fills the desktop and shows on request.** It is a
  window of its own covering the whole space between the bars, shown only
  when the pinboard button is clicked - and then just below the application
  that was in front, which stays visible above it. A close button in its
  bar hides it again. Each file's card shows a small thumbnail (the picture
  itself, or the icon for its type), and the cards' text is smaller, so a
  category holds more at a glance. It no longer has a panel to drag or
  resize, and it no longer opens by itself when the desktop starts.
- **Sticker board thumbnails as UltraFiler shows them**: a PDF's first page,
  a book's cover and a small page of a text document's first lines (Word,
  LibreOffice, Markdown, spreadsheets) instead of a type icon.
- **The Task Manager** no longer lists the desktop's own windows (itself, its
  dialogs, the Sticker board), and on Windows numbers the displays the way
  Windows' display settings do.
- **Programs that start with the desktop.** ChatCube and UltraMail can be
  ticked under *Start with the desktop* - on the settings button's
  right-click menu or in UOS-Settings > Desktop. Three seconds after the
  desktop starts, each ticked one that is not running yet starts minimized
  and works in the background: messages arrive, mail is counted on the mail
  icon. Kept in the settings file as `startWithDesktop`.

#### 2026-10-30 *0.4.3*
- **A clock on the right bar.** The framework's gauge element in its analog
  clock mode sits at the top of the right bar, the date under it and the
  whole date and time in its tooltip. A click opens the clock panel: the time
  large as an analog face and in figures, today in words, and the month on
  the calendar view with today marked. Escape or a click elsewhere closes it.
- **Pinned applications.** Right-click a running window's taskbar button, or
  a tile in the Applications window, and choose *Pin to taskbar*: the
  application joins the pinned group after the RAM disc and UltraFiler, with
  its own icon, one click to start, and *Unpin from taskbar* on its right-click
  menu. The pins are kept in the settings file (`pinnedApps`) by the
  program's path - the shortcut or the Store application's id on Windows -
  so they survive the application being renamed, and a pin whose application
  is gone shows again when it is back.
- **The loudspeaker's volume.** A click on the speaker icon opens the volume
  panel: the output's name, its volume on a slider and its mute on a switch,
  through the sound server (PulseAudio or PipeWire on Linux, Core Audio on
  Windows); where none answers the panel says so. The icon's tooltip names
  the volume ("Loudspeaker: 63%, playing"), a red dot marks it muted, and a
  change made elsewhere - the keyboard's volume keys - shows within ten
  seconds. The Task Manager is still one click away on its own icon.
- **Lock screen, and sign out, restart and shut down on Linux.** The settings
  button's right-click menu offers *Lock screen* (also Super+L) and, on
  Linux through logind as on Windows as the shell, *Sign out*, *Restart* and
  *Shut down*, each asked first. (Framework changelog:
  `desktopshell-session-audio-super-tap`.)
- **A tap of the Super key opens Applications on Linux too**, where the
  session has no other desktop to own the key; beside Explorer on Windows it
  stays the Start menu's.
- **The desktop sits on the primary monitor on Linux too.** One window
  across the whole X11 screen put the bars on the far edges of two monitors
  and, with monitors of different sizes, into the dead area where the
  shorter one ended, with the info panel out of sight. The desktop window
  now covers the primary monitor (as it did as the Windows shell) and every
  other monitor gets a wallpaper window; the clipboard, clock and volume
  panels and the notification toasts stay on the primary, and a primary
  that moves while the desktop runs is followed within seconds (the desktop
  window is made anew there and the old one closed). The bars are
  reserved with the window manager only along the edges of the whole screen
  the primary lies on (framework changelog:
  `desktopshell-session-audio-super-tap`).
- **Tray icons' menus on Linux.** With the framework's new StatusNotifierItem
  tray host (framework changelog: `desktopshell-linux-tray-host`), the
  programs' tray icons appear on the info panel on Linux as they do instead
  of Explorer on Windows, and a right click draws the icon's own menu, with
  its submenus and check marks, as a desktop menu.

#### 2026-10-22 *0.4.2*
- **The Microsoft Store copy says why it cannot become the Windows desktop.**
  Both of UltraDesktop's switches are values under `HKEY_CURRENT_USER`. A
  program running from its MSIX package writes into the package's own
  registry, which sign-in never reads, so the switch would have reported
  success and changed nothing. Run from a package, the settings menu now
  offers *Use as the Windows desktop...*, which explains this and points to
  the UltraCanvas installer. It also keeps *Close UltraDesktop*, since a
  packaged copy is always a trial run with no title bar to close.
  `--use-as-desktop` fails with the same explanation. The framework change
  behind it, `UltraCanvasDesktopShell::GetSystemDesktopSwitchUnavailableReason`,
  is in the framework changelog. The
  MSIX package now gives UltraDesktop a Start menu entry, as the installer
  does.

#### 2026-10-15 *0.4.1*
- **No console window flashes up when UltraDesktop starts on Windows.**
  `UltraDesktop.exe` is a GUI program now, so starting it beside Explorer at
  sign-in, from the Start menu or from UOS-Settings shows the desktop alone.
  Beside it, `UltraDesktop.com` is its console companion, which a prompt runs
  for the bare name: `UltraDesktop --windows` starts the `.exe`, waits for it
  and returns its exit code, as before (framework changelog:
  `windows-console-companions`).

#### 2026-10-15 *0.4.0*
- **UltraDesktop can run instead of Explorer, not only beside it.** On
  Windows, *UltraDesktop instead of Explorer* (UOS-Settings → Desktop → At
  sign-in, the settings button's right-click menu, or
  `--use-instead-of-explorer`) makes it the whole desktop from the next
  sign-in, started with the new `--shell` (framework changelog:
  `desktopshell-instead-of-explorer`). As the shell it
  - shows the programs' tray icons on the info panel, above its services, in
    their own colours: a click goes to the program, a right click opens its
    menu, two clicks are a double click, and their balloons become
    notifications (or a yellow marker and a tooltip where the build has no
    notification toasts);
  - offers *Sign out*, *Restart* and *Shut down* on the settings button's
    right-click menu, each asked first;
  - opens the Applications window on a tap of the Win key, where the Start
    menu would open;
  - covers the other monitors with its wallpaper instead of leaving them
    black, following monitors plugged in or taken away, and puts back a
    wallpaper closed with Alt+F4 within a few seconds.
- **The Applications window lists the Microsoft Store apps** (Calculator,
  Photos, Settings …) beside the Start menu's programs, with their tile
  icons, and starts them as the Start menu does.
- The sign-in starts UltraCanvasShellGuard, which starts UltraDesktop and
  starts Explorer for the session when UltraDesktop crashes three times in a
  minute or cannot start - so a broken update never leaves an empty screen.
- The settings button's menu offers what applies: beside Explorer, instead of
  it, keeping Explorer beside it again, and the way back.
  *Switch back to the Windows desktop* as the shell closes UltraDesktop and
  Explorer starts in its place at once.

#### 2026-10-14 *0.3.2*
- **The settings file lives in Application Support on macOS.** `desktop.json`
  was kept in `~/.config/ultraos` there, as on Linux, while every other
  per-user file of the desktop and its applications is in
  `~/Library/Application Support`. Its folder is now the framework's desktop
  settings folder (`UltraCanvasDesktopSettingsFolder`): `%APPDATA%\ultraos`
  on Windows, `~/Library/Application Support/ultraos` on macOS,
  `$XDG_CONFIG_HOME` or `~/.config/ultraos` elsewhere, every variable read as
  UTF-8. On the first start the old macOS folder is moved into place whole,
  the clipboard history's key with it; Linux and Windows are untouched.

#### 2026-10-14 *0.3.1*
- **The clipboard quick panel follows UltraClipboard's *Display → Icons*.**
  Set the icons left of the item text in UltraClipboard's Settings and the
  panel's Copy / Edit / Delete stand between the thumbnail and the text too;
  right, as before, is the default. The panel picks the setting up the next
  time it opens or the history changes (framework changelog:
  `clipboard-save-as`).

#### 2026-10-14 *0.3.0*
- **UltraDesktop can take the place of the Windows desktop, and give it
  back.** On Windows it now has running windows, the Start menu's programs,
  reserved bars and a screenshot (framework changelog:
  `desktopshell-windows-backend`). You can switch over in UOS-Settings →
  Desktop, from the settings button's right-click menu, or with
  `--use-as-desktop`.
  - What switching over does: the sign-in starts UltraDesktop, and
    Explorer's taskbar hides itself. Explorer keeps running underneath.
  - The way back: the same switch or menu, `--restore-desktop`, or
    uninstalling. Each removes the start at sign-in and gives the taskbar
    back the state it had before.
  - A desktop the sign-in started (`--session`) closes within a second of
    being switched back.
  - A trial run started by hand closes from the same menu.
- **No RAM disc button without a RAM disc.** An empty RAM disc folder leaves
  the button out. That is the default on Windows, which has no RAM disc of
  its own; `/dev/shm` stays the default elsewhere.

#### 2026-10-13 *0.2.2*
- **The Sticker board: files sorted into categories on the desktop.** The
  pinboard on the right bar shows a Kanban board over the wallpaper with three
  categories to begin with - Docs, Work, Home. Drop files on a category from
  the file manager and they join it at once, no question asked; a file
  dropped again moves to the new category instead of appearing twice. Each
  file is a card with its name and its type (`pdf`, `folder`, ...), the full
  path in the tooltip; a double-click opens it with its default application.
  *+ Add category* adds a category and opens its name for typing. The style
  picker switches between *Sticky notes*, *Poster*, *Schematic* and *Dark*.
  Cards are dragged between categories, the board's own *+ Add card* makes
  a plain note, the panel is dragged by its title and resized by the grip in
  its corner, and all of it comes back where it was. A new category the
  board is too wide to show is scrolled into view (framework changelog:
  `kanban-file-drop`).
- **The pinboard button opens the Sticker board.** The free notes that
  button used to show keep a button of their own, a note, right below it;
  notes already written are where they were.

#### 2026-10-08 *0.2.1*
- **The clipboard panel offers first what you are pasting into.** Super+V
  over a paint program puts its newest images (and colours) first, under
  "For UltraPaint", the first of them chosen: Super+V, Enter, Ctrl+V pastes
  the last picture even when text was copied after it. A file manager gets
  files first, an editor, an IDE or a terminal code and text, a browser
  links. What a program takes comes from its desktop entry's categories and
  file types; one that says nothing gets the history as before. The bar's
  button does the same for the window that had the focus before it was
  clicked (framework changelog: `paste-target`).
- **Super+V opens the panel every time.** About one press in two the panel
  opened and shut again at once, and Super+V over the open panel did not
  close it. The shortcut now acts when its key is let go, once however long
  it is held (framework changelog: `x11-shortcut-focus`).

#### 2026-10-07 *0.2.0*
- **Notifications appear on screen.** On ULTRA OS no notification server runs
  besides UltraMessage, which serves `org.freedesktop.Notifications` itself, so
  every application's notification - Telegram, the browser, UltraMail's new
  mail - reached the message feed and nothing drew it. The desktop now draws
  each one as a toast in the top-right corner, beside the right bar (below the
  taskbar when it runs along the top): icon, application, summary, body, the
  notification's own buttons and a close button, newest on top, four at most.
  - A click on the text does what the notification offers by default (UltraMail
    opens the mail), a button does what it says, × dismisses; the application
    is told either way, as any notification server tells it.
  - A toast goes after 8 seconds (5 for a low-priority one), not while the
    pointer rests on it; a critical one stays until closed. The feed keeps
    every notification.
  - The toasts never take the keyboard focus, and on a desktop with its own
    notification server (GNOME, Plasma, dunst) the desktop draws nothing, so
    nothing appears twice.
  - Built on the framework's new `UltraCanvasNotificationToast` element and
    host and `WindowType::Notification` (the change pending in
    `Docs/UltraCanvas/changelog.d/notification-toasts.md`).

#### 2026-10-06 *0.1.4*
- **A clipboard history that lasts.** Every copy - texts, links, colours,
  code, formatted text, images and files - is recorded into a history on
  disk, encrypted, instead of the last hundred texts of this session in
  memory. It survives logging out, and copies of images and files are kept
  too (framework changelog: `clipboard-history`).
- **The clipboard quick panel replaces the clipboard menu.** The clipboard
  button, or `Super+V` from any window, opens a panel beside the bar: a
  search field, the pinned entries and the ten latest - typing searches the
  whole history - each with a thumbnail and Copy, Edit and Delete. The
  keyboard does everything (Up / Down, Enter copies, F2 edits, Delete
  deletes with Undo, Escape closes). The *Recording* switch pauses the
  history, and *Open UltraClipboard* shows all of it in the new UltraClipboard
  application, which also edits an entry (framework changelog:
  `global-shortcut`).
- Right-click the clipboard button for *Pause recording*, *Open
  UltraClipboard* and *Clear history*; while recording is paused the button
  is crossed out.
- **A copy outlives the program it came from.** On X11 the clipboard goes
  with the program that owns it; when that program quits, the desktop puts
  its last copy back, so it can still be pasted.
- **The clipboard menu lists the newest copies, not the oldest.** The menu
  walked the history from the back, believing the newest entry was last; the
  history keeps the newest first, so once more than fifteen things had been
  copied the menu showed the fifteen oldest, oldest first, and nothing copied
  since could be chosen from it.
- **A password copied from UltraPassword is no longer kept.** The desktop's
  clipboard monitor recorded every text it saw, so a password stayed in the
  clipboard history, and its first characters in the clipboard menu, after
  UltraPassword had cleared the clipboard. Copies marked secret by their
  source are not recorded now - UltraPassword's, and those of KeePassXC and
  other password managers that mark theirs (framework changelog:
  `clipboard-secret-hint`).

#### 2026-10-05 *0.1.3*
- **The desktop keeps its settings in a Windows profile named in any
  script.** `desktop.json` lives under `%APPDATA%\ultraos`, and `APPDATA`
  was read through the narrow `getenv`, which answers in the ANSI code page;
  for a user name outside it the settings were neither saved nor read. It is
  read with the framework's `GetEnvUtf8` now (framework changelog:
  `env-narrow`).

#### 2026-10-01 *0.1.2*
- **The desktop's settings moved to UOS-Settings.** The system's settings now
  have an application of their own, UOS-Settings, and the taskbar's *ULTRA OS
  settings* button starts it. Its *Desktop* page holds what the desktop's own
  settings window held - the taskbar's edge, the wallpaper, the RAM disc, the
  file manager, the number of virtual desktops - and that window is gone.
  - UOS-Settings writes the desktop's settings file; the desktop checks the
    file once a second and, when one of those settings changed, takes it over
    and rebuilds its bars, as Apply used to. The sticky notes in the same file
    stay the desktop's: what is in memory wins and is written back.
  - When UOS-Settings cannot be started, the button says so instead of
    doing nothing.

#### 2026-10-01 *0.1.1*
- **The info panel keeps its last items on a short bar.** With five or more
  virtual desktops on a 900 px screen the organiser left the panel less room
  than its fourteen icons need, and the last of them (loudspeaker, battery,
  Task Manager) were cut off with nothing to say so. The panel is a scrolling
  toolbar, and the toolbar now marks the edge its items continue past with a
  chevron that scrolls a page when clicked (`UltraCanvasToolbar` 1.6.0); the
  wheel over the panel scrolls it as before.
- The desktop runs straight from the build tree: configuring links
  `build/share/media` to the repository's `media/`, where the bar icons and
  the wallpaper are found.

#### 2026-09-29 *0.1.0*
- **First release.** UltraDesktop (`Apps/UltraDesktop`) is the ULTRA OS
  desktop: one screen-sized window at the bottom of the stack (the new
  `WindowType::Desktop`) holding the wallpaper and two bars, built from
  UltraCanvas elements on the new `UltraCanvasDesktopShell` module, which is
  where every window, desktop, device and launcher question is answered.
  - **Taskbar** on the left by default, or on the top or bottom edge (the
    settings, or `--edge` for one run): ULTRA OS settings and the app
    starter at the top, the running applications in the middle — one toggle
    per open window with the application's own icon, the active one
    highlighted, a click activates or minimizes, a right-click offers
    Activate, Minimize, Move to desktop and Close, drag to reorder, and the
    group scrolls with the wheel when it is full — and the pinned RAM disc and
    UltraFiler at the bottom. The groups are joined by the S-curve
    `UltraCanvasWaveSeparator`. The bars' edges are reserved with the window
    manager (`UltraCanvasDesktopShell::ReserveScreenEdges`), so a maximised
    application window stops short of them instead of covering them.
  - **Right bar**: the desktop organiser (the virtual desktops as the window
    manager has them — its count is read at start-up and followed when it
    changes; the settings' count where there is none to ask, and choosing a
    count in the settings asks the manager for that many — the Stickerboard
    toggle, the clipboard history menu
    and the screenshot button) above the info panel with the devices and
    services. A red marker means a device is on (webcam, microphone,
    Bluetooth; a link that is down), a yellow one activity (download, upload,
    loudspeaker, VPN), and pill badges carry counts (Email 14, USB 3, the
    battery's percentage, the keyboard layout). Every marker is an
    `UltraCanvasToolbar` item badge fed by
    `UltraCanvasDesktopShell::ReadDeviceActivity` every two seconds, and the
    mail count is the notice UltraMail publishes.
  - **Stickerboard**: sticky notes over the wallpaper — an
    `UltraCanvasTextArea` on a coloured card, dragged by its bar, six papers
    to cycle, kept in the settings so they come back where they were.
  - **Apps window**: every installed application from its desktop entry,
    as icon tiles with a filter box; **Task Manager**: the open windows
    with Activate and Close, and the machine on the framework's hardware
    panel; **Settings**: the taskbar's edge, the wallpaper, the RAM disc, the
    file manager, the number of virtual desktops.
  - Headless `--windows`, `--apps`, `--devices` and `--screenshot [file]`
    print what the module sees and exit.
