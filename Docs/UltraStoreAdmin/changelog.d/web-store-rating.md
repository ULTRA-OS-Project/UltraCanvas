- **The HTML web store shows an app's rating**, on its card and its page and as `aggregateRating` in the page's structured data, without which Google shows no
  stars for an app. The figures are the marketplace's: they come with its app object (`GET /v1/apps/<id>`, `app import`). There is no field and no command to
  type one, and an app nobody reviewed has neither stars nor a claim of them. With `market.url` set the stars lead to the reviews.
- The structured data names an app's category as Google does (`UtilitiesApplication`, `DesignApplication`, ...); the store's own names were none it knows.
