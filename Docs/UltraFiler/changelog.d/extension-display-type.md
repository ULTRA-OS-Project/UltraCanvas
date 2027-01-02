- **An extension can bring a display type of its own.** `UltraFilerExtension`
  is told of each folder display as it is made (`OnFilerCreated`) and when the
  user chooses another display type (`OnViewChosen`); *Force-directed tree* and
  *3D* are in the *View* box on every display that has a view for them. Without
  an extension nothing changes, and a folder remembered in such a type opens
  in the one shown before.
