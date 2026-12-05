- **UltraCanvasRichTextEdit: a chart in a document can be selected and
  changed.** `GetSelectedChartFrame` and `GetSelectedChart` say which chart is
  selected (a click selects it as it selects a picture, with the same outline
  and handles); `SelectChart(frameIndex)` selects one; `SetSelectedChart`
  gives it another kind, title, legend or data in one undo step, and the
  chart engine draws it anew; `RemoveSelectedChart` takes it out (as Delete
  does); `InsertChart(..., select)` selects the chart it puts in. An undo or
  redo makes the view's engine charts anew.
- **UCRichDocumentEditor: `GetFrameIndexAt`, `FindFrame`, `GetChart`,
  `SetChart`.** `SetChart` draws the frame's shapes again for the new chart
  (its name and its run's alt text follow the title) and records the frame
  in its undo step, so Undo and Redo give the chart back.
