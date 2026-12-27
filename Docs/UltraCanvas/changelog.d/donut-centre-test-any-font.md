- **`DonutCenterRenderTest` passes whatever font stands in for Arial.** It drew
  "77%" at 15 px into the hole of a 128 px donut, where the number fits only
  when Arial resolves to Liberation Sans; on the Linux arm64 runner, where it
  resolves to a wider font, nothing was drawn and the row was red on `main`
  and on every pull request built with it. The chart is 256 px now.
