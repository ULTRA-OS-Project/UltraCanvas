- **`UltraScriptRecorder`: what a person does in an application, as an
  UltraScript** (`Docs/Modules/UltraScript/README.md`). The application says
  what each action came to; the recorder names the objects, writes loops, and
  follows Undo and Redo. ArtCreator is the first with it.
- **`VectorHistory::BeforeLastStep` / `AfterLastStep`**: the document before
  and after the step Undo would take back, to see what was done.
