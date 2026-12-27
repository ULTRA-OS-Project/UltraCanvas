- **Affiliates earn 30 % on ULTRA OS software and 10 % on ULTRA OS hardware**
  (portal 0.25.0), on every sale; everything else stays at 5 % and whatever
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
- **An affiliate is mailed when the place their commission is paid to
  changes** - the bank details or the Skrill address, in the application or
  on the page in the browser. The mail goes to the account's address, shows
  the old and the new details with all but the last four digits hidden, and
  says what to do if it was somebody else. The change is in the audit log.
- **Erasing an account takes the affiliate's Skrill address with it.** The
  bank details went already, the address stayed in the emptied profile.
