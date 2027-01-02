# Apps/ChatCube/ui/ChatCubeProfileWindow.cpp

- **0.1.12** (2027-01-01) the corners are the theme's
- **0.1.11** (2026-12-27) a phone number is confirmed only with a paid plan (relay 1.19): the pass of the owner's ULTRA OS Cloud account is shown to the relay when the window opens (ShowPlan), the row under the number says when a plan is what is missing, and Getting this ID back says that the number does it too
- **0.1.10** an e-mail with the address's link, or an SMS with the phone number's code, that could not be sent is said: under the field, in place of what to do with it (UpdateVerification), after Save profile and after Send again
- **0.1.9** opens over the main window, centred on it and on its monitor (its parent), not at a place worked out by hand
- **0.1.8** a narrow window (a phone): the cards, the fields and the texts as wide as it has room for (FitWidths)
- **0.1.7** ConnectionChanged; UpdateRecovery says the relay cannot be reached while it cannot
- **0.1.6** SavePicture: the picture saved and sent as soon as it is chosen or removed
- **0.1.5** PictureAfterFailedSave: a picture stored by a save that then failed (the relay out of reach, or refusing the rest) is shown as saved and told to the main window, which kept the logo beside the ID until the next start
- **0.1.4** the profile picture: UltraCanvasProfilePictureEditor at the head of the card, kept under 32 KiB, sent with Save profile (UltraIMAccountProfile::pictureChanged)
- **0.1.3** follows a change of the look while open (OnLook, SetInk); the scroll bar and the dropdown in the theme's colours
- **0.1.2** the e-mail address confirmed by the link e-mailed to it (Check, Send again); recovery by an e-mailed link, on once the address is confirmed
- **0.1.1** confirming the e-mail and phone with the relay's codes; account recovery on or off
- **0.1.0**
