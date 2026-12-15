- **SmartHome: who is home.** `SetPersonPresence`, `SetPersonLocation` (home
  within `SetHomeRadius` metres of `SetHomeLocation`, 100 by default; someone
  home leaves only 50 m past it), `RemovePerson`, `GetPresence`,
  `IsAnyoneHome`. A person's first report is not an arrival. The store keeps
  who is home and the radius, never a position.
- **SmartHome: location triggers run.** `{"type":"location","event":...}`
  fires on `arrive`, `leave`, `firstArrive` (into an empty home) or
  `lastLeave`, for one `person` or anyone; the conditions "someone home",
  "nobody home" and "<person> is home / is away" read the same.
- **SmartHome: editing an automation kept its trigger but dropped its
  conditions.** `SmartHomeAutomationEditor` now reads them back, and writes
  location triggers and presence conditions.
