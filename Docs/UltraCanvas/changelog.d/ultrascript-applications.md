- **UltraScript controls other applications** (`Docs/Modules/UltraScript/README.md`,
  *Other applications*): `application("UltraPaint")` in a script, and `tell
  application "UltraPaint"` in the Natural and Classic syntaxes. Every
  application with one copy per user (`ultracanvas_single_instance()`) can be
  controlled without a change to it - its windows, buttons, fields, menus and
  `open(path)` -, over UltraMessage, and **asks its user first**, once for each
  application that wants to.
  - An application gives scripts of others what its own find with
    `UltraScriptApplications::SetVisitor`; such a script is one piece of work
    there as well, kept or taken back as a whole.
  - `UltraScriptInterface.h` stands on what elements tell assistive
    technology, so an icon button with `SetAccessibleName()` can be scripted;
    a field without a name goes by the label in front of it.
    `UltraCanvasSingleInstance::SetScriptable(false)` keeps scripts out.
- **UltraMessage keeps which application may control which**:
  `UltraMsg_CheckPermission`, `UltraMsg_GrantPermission`,
  `UltraMsg_ListPermissions`, `UltraMsg_RevokePermission`, and
  `ultramsg permissions`. A permission is for one program file of the caller,
  as the operating system reports it.
- **A drop-down list, tabs and a text area take a value from assistive
  technology** (`SetAccessibleValueText`): an item or a tab by its text, a
  whole text as one undo step.
