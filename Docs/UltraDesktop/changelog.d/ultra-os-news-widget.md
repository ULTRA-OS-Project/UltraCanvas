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
