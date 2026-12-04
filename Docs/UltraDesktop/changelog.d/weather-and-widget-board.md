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
