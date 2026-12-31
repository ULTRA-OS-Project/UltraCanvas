- **A post's structured data names its author, picture and last change.** The `Article` had a title, a date and an address only. It now carries the author, the
  publisher, the social card's picture (or the first in the post), `dateModified`, the description and the language.
  - A post has an **Author**, in the property pane and as `author` in its file; the name stands under the post's title too. Without one the site's owner is
    named, as an organisation.
  - A page or post that is saved with a change keeps the day of it (`modified`), and the sitemap's `lastmod` says it.
  - The WordPress import takes both from the export: the author by the name readers see, not the sign-in name.
