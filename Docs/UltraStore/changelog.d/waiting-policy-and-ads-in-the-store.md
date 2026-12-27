- **A new product is looked at once** (portal 0.26.0). A merchant sends a new
  product to the store; the operator sees on the review queue what a buyer
  would see and releases it, or asks for a change with a reason. Released, it
  is its merchant's: edits, *Take down* and *Publish* need no second look. The
  switch *Look at new products first* on the review queue turns this off. What
  is in a shop today stays there.
- **The advertisement of a product waits for the operator too**, under *Ads to
  confirm* beside the direct ads. A new name, summary, cover or maker waits
  again; the price does not. An app's advertisement needs no second look, its
  releases are reviewed.
- **An advertising policy is prepared**, and the operator reads, changes and
  puts it in force at *Advertising*, *Policy*. Until then the review queue says
  that none is in force. From then on nobody advertises without accepting it.
- **The portal tells the team's applications what waits**
  (`GET /v1/operators/waiting`): ads, releases of apps, products, publishers,
  affiliates and reports. UltraStoreAdmin warns from it.
