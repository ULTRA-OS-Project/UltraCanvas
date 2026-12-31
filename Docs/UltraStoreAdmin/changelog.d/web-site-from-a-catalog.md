- **`ultrastoreadmin web-site` builds the HTML web store from a catalog somebody published**, as a site of its own: the UltraStore portal's catalog as an UltraSite
  store beside its Django pages. The catalog's signature and age are checked as the store does it, the pages are hidden from search engines unless `--index`, an
  unchanged catalog writes nothing, and a folder with other files in it is refused. The server's part is one nginx file (`ultrasite-nginx.conf`).
- **The HTML web store has a page for each publisher**, a row for each category on *Discover*, other publishers' apps of the category on an app's page, and links to
  the marketplace for *Sign in*, the reviews and *Report a problem* when `market.url` is set.
- **The HTML web store has the design of the portal**: the same widths, header, featured app, cards, category lists with a price and an order, an app's page with its
  facts beside the text, the reviews, the invitations to publish and to advertise. A price and an order need no reload; without a script the price is a page.
  `web-site --market reviews,ads,affiliates` names what the marketplace has beside its shops, `--dark` adds the dark look.
- Fixed: a catalog that names its pictures by their full address, as the portal's does, gave a web store without pictures (`/https://...`).
- The start page no longer moves while its screenshot loads, for a catalog that does not say the picture's height.
- `upload` sends a web store's pages after the stylesheet and the pictures they name.
- `scripts/compare_web_stores.mjs` measures the two web stores the same way, page by page, on a phone and on a desktop.
