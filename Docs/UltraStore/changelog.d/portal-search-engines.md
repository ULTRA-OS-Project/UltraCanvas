- **The portal tells search engines what its pages are** (`web/seo.py`, the README's *What a search engine reads*). The store's pages were titled *ULTRA OS*
  and had no canonical link, searches and filtered lists were indexed as pages of their own, and the sitemap left out the categories, the shops, the products
  and the news.
  - The store's pages are *UltraStore* in the title and have a description each; every public page names its one address; searches, filtered and empty lists,
    unlisted apps and the pages of an account carry `noindex`.
  - `/sitemap.xml` lists everything that is public, each with the day it last changed.
  - An app's page says what it is as structured data - name, category under Google's name for it, systems, version, price, publisher - and its rating and
    reviews when it has some. None is claimed for an app nobody reviewed.
