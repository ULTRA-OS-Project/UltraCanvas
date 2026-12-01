- **Each application the emulator test starts has to show it did its job.**
  UltraPaint opens a JPEG, UltraFiler a folder and ArtCreator an SVG, all
  from the media MobilePC carries, and the test fails unless each says what
  it made of it: the picture's size (1000 x 563), the folder's entries, the
  drawing's shapes. Starting was all it checked for UltraPaint and UltraFiler
  before. MobilePC logs the same for anything handed to them with `--open`.
