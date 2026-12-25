- **Three demo drawings that were other companies' designs are replaced by
  our own.** The AI Artwork page showed a Star Wars figure, and the DWG and
  DXF page a Star Wars ship and an Audi from a download site. A package that
  carries `media/`, such as the demo's for the Microsoft Store, published them
  with it.
  - In their place: `lighthouse.ai` (line art in Illustrator's private data,
    behind an empty PDF page), `cable-stayed-bridge.dxf` (LWPOLYLINEs and
    LINEs, declared in metres) and `bicycle.dwg` (AutoCAD 2000, a wheel block
    inserted twice). `media/vector/make_samples.py` writes all three.
  - The fuzzing of the DWG reader takes its compressed R2013 drawing from
    `media/3D/DWG` now.
