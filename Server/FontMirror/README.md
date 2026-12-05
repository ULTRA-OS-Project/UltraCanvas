# The font mirror

The fonts FontFinder offers, served from our own server rather than from
the sites they come from: the openly licensed families of
[google/fonts](https://github.com/google/fonts), copied byte for byte into a
static folder with a signed catalogue. FontFinder reads the catalogue,
shows the previews, and downloads a family's files from here to install them
(`UltraCanvasUserFonts.h`).

Why a mirror rather than the original sites, in short:

- **Privacy.** A preview or an install tells only our server the user's
  address, not Google's or a dozen others'. A German court held in 2022
  that loading Google Fonts from Google's servers breaches the GDPR
  (LG München I, 3 O 17493/20).
- **Stability.** The Google Fonts API needs a key in every client, and the
  other sources have no API at all and change their downloads without
  warning. Here a change upstream reaches only this builder, never a user.
- **Integrity.** The catalogue is signed and names every file by its
  SHA-256, so a client installs exactly what was reviewed here. Fonts are
  parsed by FreeType on the user's machine and have been an attack route
  (CVE-2025-27363).
- **Licences.** Only families whose licence allows redistribution are
  admitted, each with its licence text.

## Layout

```
mirror/
  catalog.json            every family, its files, licences and preview
  catalog.json.sig        Ed25519 signature of catalog.json's exact bytes, hex
  files/ab/<sha256>.ttf   each font file, named by its SHA-256
  licenses/<sha256>.txt   each licence text, the same way
  previews/<sha256>.png   each family's name drawn in itself
```

Everything but `catalog.json` and its signature is named by its content and
never changes once written. A CDN or a client can cache it for ever, and a
family that changes upstream gets new files beside the old ones, so a client
still holding the previous catalogue finds what it names. The signature and
then the catalogue are written last, each by a rename, so a reader never
sees a catalogue that names a file not yet there. A client that happens to
read the new signature with the old catalogue refuses it once and fetches
both again.

## The licence policy

A family is published when all of this holds:

| Check | Why |
|---|---|
| It is under `ofl/` (SIL Open Font License 1.1), `apache/` (Apache License 2.0) or `ufl/` (Ubuntu Font Licence 1.0), and its `METADATA.pb` says the same licence | All three allow redistribution of unchanged fonts with their licence. A family whose folder and metadata disagree is not guessed at. |
| Its licence text is there (`OFL.txt`; `LICENSE.txt`; `UFL.txt` or `LICENCE.txt`) | The licences require the text to go with the fonts. `NOTICE`, `COPYRIGHT.txt` and `TRADEMARKS.txt` are published beside it when the family has them. |
| Every file its `METADATA.pb` lists is there, is a `.ttf`, `.otf`, `.ttc` or `.otc`, and is a whole TrueType or OpenType font (`fontmirror/fontfile.py`: the sfnt header, every table inside the file, `cmap`, `head`, `name` and outlines present) | It is what `UltraCanvasUserFonts` installs on every platform, so nothing is offered that an install would refuse. A failed download or a web font never gets in. |
| It is not listed in `exclude.txt` | Curation: a family left out by hand, with the reason on its line. |

The files are copied unchanged: no subsetting, no conversion, no renaming
inside the font. Under the OFL, a modified font may not keep a Reserved Font
Name.

Every family left out is listed with its reason at the end of a build
(`--report` writes the list as JSON).

## The catalogue (schema 1)

```json
{
  "format": "ultraos-font-catalog",
  "schemaVersion": 1,
  "generatedAt": "2026-12-05T07:40:45Z",
  "sources": [{"name": "google/fonts", "url": "https://github.com/google/fonts",
               "commit": "4662aa00aa3cbe69de11428b65ead922c2ab9683"}],
  "licenses": ["Apache-2.0", "OFL-1.1", "UFL-1.0"],
  "previewScale": 2,
  "families": [{
    "id": "playfair-display",
    "name": "Playfair Display",
    "category": ["serif"],
    "designers": ["Claus Eggers Sørensen"],
    "license": "OFL-1.1",
    "licenseFiles": [{"name": "OFL.txt", "path": "licenses/566b….txt", "sha256": "566b…"}],
    "dateAdded": "2011-11-16",
    "subsets": ["cyrillic", "latin", "latin-ext", "vietnamese"],
    "primaryScript": "",
    "variable": true,
    "axes": [{"tag": "wght", "min": 400.0, "max": 900.0}],
    "description": "Playfair is a transitional design. …",
    "preview": {"path": "previews/60c8….png", "text": "Playfair Display", "width": 179, "height": 40},
    "repository": "https://github.com/aaronbell/Playfair-Display",
    "upstream": "https://github.com/google/fonts/tree/4662aa0…/ofl/playfairdisplay",
    "size": 579412,
    "files": [{
      "name": "PlayfairDisplay[wght].ttf",
      "style": "normal",
      "weight": 400,
      "fullName": "Playfair Display Regular",
      "postScriptName": "PlayfairDisplay-Regular",
      "outlines": "TrueType",
      "path": "files/c4/c40f….ttf",
      "sha256": "c40f…",
      "size": 300724,
      "upstreamUrl": "https://raw.githubusercontent.com/google/fonts/4662aa0…/ofl/playfairdisplay/PlayfairDisplay%5Bwght%5D.ttf"
    }]
  }]
}
```

- `families` are sorted by name. `id` is the name in lowercase with
  hyphens, and unique.
- `category` is one or more of `serif`, `sans-serif`, `display`,
  `handwriting` and `monospace`.
- `subsets` are Google's script and language subsets (`latin`, `cyrillic`,
  `thai`, …), for filtering by the script a font covers.
- `files[].name` is the name to install the file under
  (`UserFontInstallOptions::fileName`). `path` is where it is in the
  mirror, and `sha256` is checked after the download and before the install.
- `upstreamUrl` is the same file in google/fonts at the pinned commit: for
  credit, and for a client that is allowed to fall back to the original
  source when the mirror cannot be reached. The hash still has to match.
- `preview` is a strip of black glyphs on transparency, `height` logical
  pixels tall and drawn at `previewScale` times that. The client tints it to
  its text colour. `text` is what it shows: the family's name, or a few of
  its own letters when it cannot draw its name in Latin. It is `null` in a
  mirror built without Pillow.
- A client reads `schemaVersion` and refuses a catalogue newer than it
  understands. Fields may be added within version 1, so a client ignores
  fields it does not know.

## Commands

```bash
cd Server/FontMirror
pip install -e '.[previews]'        # cryptography, and Pillow for the previews
```

```bash
python3 -m fontmirror keygen
```

`keygen` makes the signing key once, on the publishing machine. Keep the
seed secret; the public half goes into FontFinder.

```bash
python3 -m fontmirror fetch --dest ~/google-fonts
```

`fetch` checks out google/fonts at the commit `sources.json` pins.

```bash
FONTMIRROR_SIGNING_SEED=… python3 -m fontmirror build --source ~/google-fonts --out /srv/fonts --report build-report.json
```

`build` builds the mirror, or brings an existing one up to date.

```bash
python3 -m fontmirror verify --out /srv/fonts --public-key <hex>
```

`verify` checks the signature and every file's hash.

`build` refuses to run without a signing key (`FONTMIRROR_SIGNING_SEED`,
or `--seed-file`). `--unsigned` builds a test mirror, which FontFinder does
not accept. Further options:

- `--family playfairdisplay` (repeatable) builds only the folders named.
- `--no-previews` skips the previews.
- `--prune` deletes files the new catalogue no longer names. Leave it off
  for a while after a family changes, so clients holding the previous
  catalogue can still download.
- `--generated-at` or `SOURCE_DATE_EPOCH` sets the catalogue's date, so
  two builds of one commit give the same bytes.

A first build of the whole collection writes a few gigabytes. A rebuild
only writes what changed.

## Updating

Move the pin in `sources.json` to a newer google/fonts commit in a pull
request: the reviewer sees what moved. Once it is merged, the publish
workflow builds and uploads the new mirror (*Publishing*). Families that
changed get new files, and the old ones stay on the server.

## Publishing

The mirror is published by the **Font mirror publish** workflow
(`.github/workflows/font-mirror-publish.yml`). It builds the mirror on a
GitHub runner from the pinned commit, signs it, checks the signature
against a key FontFinder trusts (`Apps/FontFinder/keys/*.pub`), and
uploads it to the UltraOS server over SFTP with
`scripts/upload-font-mirror.sh`. It runs when the pin, `exclude.txt`, the
builder or FontFinder's keys change on `main`, and by hand from the Actions
tab.

The upload sends only what the server does not have yet. The server keeps
a `published.txt` listing what is up, and an upload cut off half-way
continues where it stopped. Every file goes up as `.part` and is renamed
when complete. The signature and the catalogue go last, so FontFinder sees
a new list only once every file it names is there. Nothing is deleted.

### Setting it up, once

1. On a machine you trust, make the signing key:

   ```bash
   cd Server/FontMirror && python3 -m fontmirror keygen
   ```

   Commit the public key as `Apps/FontFinder/keys/ultraos-2026.pub` (64 hex
   digits on the first line). FontFinder is built with it from then on.
2. Store the seed as the repository secret `FONTMIRROR_SIGNING_SEED`
   (Settings > Secrets and variables > Actions). Keep a copy offline: a
   lost seed means a new key and a FontFinder release.
3. On the server, make the directory the mirror goes in and serve it as
   `https://fonts.ultraos.eu/v1` (a DNS record for `fonts.ultraos.eu` and a
   virtual host, or the address you choose in `FONTFINDER_SERVERS`). Set
   `FONTMIRROR_SFTP_DIR` to it, as a variable or a secret.
4. The SFTP account is the SDKs' (`ULTRAOS_SFTP_*`,
   `scripts/upload-sdk-website.sh`) unless `FONTMIRROR_SFTP_HOST`,
   `_PORT`, `_USER`, `_KEY` and `_KNOWN_HOSTS` name another.
5. Run the workflow by hand with *check only*: it logs in and writes,
   renames and deletes a probe file in the directory. Then run it without.
   The first run draws every preview and uploads a few GB; later runs
   upload only what changed.

### The server

| Path | Cache |
|---|---|
| `files/`, `licenses/`, `previews/` | `Cache-Control: public, max-age=31536000, immutable` |
| `catalog.json`, `catalog.json.sig` | `Cache-Control: no-cache` (revalidated with an ETag), served gzip-compressed |
| `published.txt`, `*.part` | not served |

Apache takes these rules from the `.htaccess` the upload puts next to the
catalogue (`scripts/font-mirror.htaccess`; `AllowOverride` must allow
`FileInfo`, `Indexes` and `AuthConfig`). On nginx:

```nginx
location /v1/ {
    alias /srv/fonts/;          # FONTMIRROR_SFTP_DIR
    autoindex off;
    types { application/json json; font/ttf ttf; font/otf otf; font/collection ttc otc; image/png png; text/plain txt; }
    location ~ "/[0-9a-f]{64}\.(ttf|otf|ttc|otc|txt|png)$" { add_header Cache-Control "public, max-age=31536000, immutable"; }
    location ~ "/catalog\.json(\.sig)?$" { add_header Cache-Control "no-cache"; gzip on; gzip_types application/json; }
    location ~ "(/published\.txt|\.part)$" { return 404; }
}
```

Keep no access logs with client addresses: the mirror's privacy is the
reason it exists. The traffic is small. A family is 0.1 to 5 MB (a few CJK
families are more), so 10,000 installs a month come to about 20 GB, and the
catalogue for the whole collection is a few megabytes before compression.

FontFinder (`Docs/FontFinder/README.md`) takes the address from the build
(`FONTFINDER_SERVERS`, default `https://fonts.ultraos.eu/v1`) and the
public keys it trusts from `Apps/FontFinder/keys/*.pub`, compiled in. Until
the production key is committed there, a test mirror is opened with
`FontFinder --mirror <folder or URL> --trust-key <hex>`.

## Tests

```bash
cd Server/FontMirror && python3 -m unittest discover -s tests
```

The tests build a small google/fonts tree from the repository's own fonts
(`media/fonts`): three good families and eight that are left out, each for
its own reason. They check the catalogue, the content-addressed layout, the
signature, that a rebuild changes nothing, pruning and verification, plus
the `METADATA.pb` and font readers. CI runs them
(`.github/workflows/font-mirror.yml`).
