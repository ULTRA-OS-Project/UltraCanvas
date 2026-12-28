- **Affiliates earn 30 % on ULTRA OS software and 10 % on ULTRA OS hardware**
  (portal 0.28.0), on every sale; everything else stays at 5 % and whatever
  its publisher adds. The 5 % come out of the store's fee as before, the rest
  out of the ULTRA OS Project's own proceeds. The rates and the publishers
  they are for are settings.
- **Hardware can be advertised.** The affiliates' product list has the paid
  products of every shop now, not the apps alone, and a purchase through the
  marketplace's basket earns the affiliate whose link led to it: the basket
  dropped the link until now. Delivery charges are not part of a commission.
- **The affiliate programme has an application of its own**, UltraAffiliates,
  signed in with the UltraAccount. The portal answers it under
  `/v1/affiliates/` with the new scope `affiliate`.
- **Whoever changes where their money goes is mailed, and payouts wait**: a
  publisher's owner and an affiliate alike, for the bank details and the
  Skrill address, wherever they were changed. The mail goes to the account's
  own address, shows the old and the new details with all but the last four
  digits hidden, and says what to do if it was somebody else. For seven days
  (`ULTRASTORE_PORTAL_PAYOUT_DETAILS_HOLD_DAYS`) no payout is made to the new
  details; one that was due in them is made up by the daily maintenance. The
  operator's payout pages list who waits, and
  a payout that was made without details is not marked paid before the days
  are over. The change is in the audit log.
- **Erasing an account takes the affiliate's Skrill address with it.** The
  bank details went already, the address stayed in the emptied profile.
- **Timers, ready to be switched on** (`Server/UltraStorePortal/deploy/`):
  `ultrastore-portal-daily.timer` starts the new `ultrastore-portal maintain`,
  every module's daily work in one run - commissions approved, payouts that
  waited made up, recurring payments ended, accounts erased, uploads and old
  rows tidied up - and `ultrastore-portal-payouts.timer` makes last month's
  payouts out on the first (`maintain --monthly`). A part that fails keeps no
  other from running. The operator's first page says when nothing has run for
  two days, and what failed. Timers of one's own for the single commands are
  to be switched off for these.
- **A commission on hardware is approved 30 days after its delivery**, no
  longer after the payment: a parcel that comes late can still be sent back
  when the old 30 days were over. The affiliate reads *waiting for delivery*
  until the seller marks it delivered; one that was sent and is never marked
  delivered counts as delivered 30 days after it was sent
  (`ULTRASTORE_PORTAL_DELIVERY_ASSUMED_DAYS`), and a return that is asked
  for has 30 days before the commission is approved. Software counts from the
  payment as before.
- **A seller's share of goods is paid out by the same rule**: 30 days after
  the delivery, no longer after the payment, so nobody is paid for a parcel
  that is still under way. *Sales* in the developer console says which share
  waits for a delivery, and *Deliveries* what marking a parcel starts. What is
  given back of goods whose share was not paid out yet waits with that share
  and no longer comes off what other sales brought. Apps, media and trade
  offers count from the payment as before.
- **What was never marked sent is never paid out**, neither the seller's
  share nor an affiliate's commission: nobody is paid for goods they did not
  ship. *Sales* says *not marked sent* beside such a share, *Deliveries* that
  it is not paid out, and a seller who forgot is paid once they mark it.
  Goods refunded before they were sent are settled with the refund.
- **A seller can give a tracking link** with the carrier and the number, when
  they mark a parcel sent or later, and change or remove it while the parcel
  is on its way. The buyer's order page has *Follow the parcel* and says which
  site the link leads to; only https addresses are taken.
- **The buyer is told how far the parcel is**: a mail when it is sent, when a
  tracking link comes or changes, when it was delivered and when a return is
  refunded, each with the link and the page of the purchase.
- **The UltraStore application shows it too.** Signed in, *Your parcels* on
  the account's page lists what was bought and how far it is, with *Follow
  the parcel* and *Your purchase*; what is new is marked, and the number of
  news stands beside the name in the header. Whoever is signed in from before
  signs in once more to allow it.
- **Sellers get a mail when goods are sold**: what was bought, for how much and
  the page to send it from, one mail for everything of theirs in a basket. It
  goes to the shop's support address, its owner and its developers.
- **Sellers are reminded of parcels they did not mark as sent**, three days
  after the payment and then every week, in one mail for all of them. A
  product that promises a longer delivery gets that time first; the store sets
  the days or switches the reminder off.
- **Goods can be bought again**: whoever had bought one while signed in read
  *You own this. The file is on your order page* and could not buy another.
- **Deliveries lists first what waits for the seller**: goods asked to be
  taken back, then parcels to send, then those on their way.
- **Signing in once more in UltraStore goes to the account the person is
  signed in at**, no longer always to the built-in address.
- **Goods bought without the basket are on the Deliveries page** as well,
  so they can be marked sent; those sold before the update are added.
- **A parcel whose money went back before it was sent cannot be marked sent**
  any more; the seller reads *Refunded: do not send it*.
- **A parcel is marked sent and delivered once.** A second *Delivered* moved
  the day, and with it the buyer's days to send the goods back.
