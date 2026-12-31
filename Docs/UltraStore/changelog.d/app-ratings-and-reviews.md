- **An app has ratings and reviews** (`Server/UltraStorePortal` 0.34.0, its README's *Ratings and reviews*). A signed-in person gives an app one to five
  stars and, if they like, a line and a text, once for each app, and changes or deletes them later. The app's page shows the average, how many gave how many
  stars and the most helpful reviews; `/apps/<id>/reviews/` has all of them; the cards show the stars, and a list sorts by *Best rated*. While nobody has
  rated an app its page asks for the first review.
  - An app only for buyers is reviewed by who paid for it, and a buyer is marked; the publisher and the store's staff do not review.
  - The publisher answers in the console (*Reviews*); anybody reports a review; the operator takes one off the page with a reason its writer reads, and puts it
    back. The figures are counted from the reviews and typed nowhere.
  - The signed catalog carries an app's `rating` (average, count), brought up to date once a day by `ultrastore-portal reviews maintain`, a part of the daily
    timer. **After the update: `migrate`**, as with every one.
- **The desktop store shows an app's stars** on its card and on its page, with *Reviews* leading to the marketplace's page (`Catalog.h` 0.10.0: `Rating`). A
  rating in a catalog that is none is ignored and the app stays.
