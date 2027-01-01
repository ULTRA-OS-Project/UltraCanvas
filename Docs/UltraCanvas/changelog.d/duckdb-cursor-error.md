- **A DuckDB cursor whose query fails says why, and never that it was
  cancelled.** DuckDB 1.5 stops its other workers with the connection's own
  interrupt when a row cannot be computed, and a reader that looked at that
  moment was told "Interrupted!", the error lost: one failing query in twenty,
  reported as `Cancelled`, so an export or a comparison in UltraDBAdmin ended as
  if someone had stopped it. The driver takes an interrupt nobody asked for as
  a failed query and runs it again, its rows dropped, to read the error; one
  that took more than five seconds to fail answers that the reason is lost.
