- ***Export with Options* writes a copy.** The exported file became the open
  image's own: the next *Save* wrote over the export instead of the original,
  and unsaved changes no longer counted as unsaved, so closing the image did
  not ask. The image now keeps its file, its layers and its unsaved changes.
  - A layered image's export is proposed as `work.png`, not as `work.ucd.png`.
