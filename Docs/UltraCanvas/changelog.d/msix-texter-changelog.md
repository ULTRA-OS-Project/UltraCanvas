- **UltraTexter's own MSIX package carries its changelog**, so *Info >
  Changes* opens it there. The entry opens
  `Resources/Docs/Texter/CHANGELOG.md`, and the package of one application
  left `Resources/Docs` out: `APP_RESOURCES` in `scripts/make_msix_layout.py`
  now names `Docs/Texter` for Texter, and the packaging fails when `dist/`
  has not got it. A test holds the list against every path under `media/`
  and `Docs/` that UltraTexter's sources name.
