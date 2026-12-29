# The ultraos.eu homepage

The new homepage of <https://ultraos.eu> and the site structure behind it.
Plain HTML and CSS with a small script for the menu; nothing is loaded from
other servers. Open `index.html` in a browser to see it.

| File | |
|---|---|
| `index.html` | the page |
| `assets/site.css` | the look; the colours are the logo's, the font is Ubuntu, as in the apps |
| `assets/site.js` | the menu: one open at a time, Escape closes it, the Menu button on phones |
| `assets/icons/` | the app icons, from `media/appicon/` |
| `assets/img/` | the logo (`media/images/ultraos/`), the phone picture of the current site, UltraFiler and FontFinder from their UltraStore pages, the chord chart from the UltraCanvas browser demo |

Every link leads to a page that exists today or to a section of this page.

## What the current site has

Read on 2026-12-29: WordPress with Elementor, 44 pages and 2 posts, 12 entries in the main
menu. The homepage runs through 18 editions and target groups at full length;
UltraStore, hardware, services and education have no place in the menu.

Found on the way, all of it on the live site:

- `/about-us/` is empty, and the homepage's *About Us* button leads to the plan.
- The company is *Cloverleaf RISC OS Computer UG* on the homepage and in every
  footer, and *ULTRA OS Development GmbH* on `/contact-us/`. The new page uses
  the GmbH, as the licence and the privacy declarations do.
- The German telephone number dials the Thai one.
- There is no imprint and no privacy policy for the website. *Privacy* in the
  footer opens UltraMail's, *Terms of service* is not a link, and the
  newsletter asks people to accept a policy they cannot read.
- The FAQ promises Windows and macOS support for November 2025, and one answer
  has two texts mixed into each other.
- *8 ULTRA OS Variants* is followed by ten.
- The two offers name PixelEd, ArtBox and ChatBox; the menu calls them
  UltraPaint and ChatCube. The new page uses the menu's names.
- `/sample-page/`, `/my-page/`, `/2090-2/`, `/sankey-manual/` and
  `/hello-world/` are leftovers that search engines can find.

## The new structure

| Menu | On the homepage | Pages under it |
|---|---|---|
| **Products** | the two versions compared, planned editions, product information | one page per edition and per program, downloads |
| **UltraStore** | the 14 apps, each linked to its store page; selling, affiliates, news | `store.ultraos.eu` |
| **Hardware** | devices with target prices, systems for local AI, processors | *new:* `/hardware/`; `/local-ai/` |
| **Services** | for companies and public bodies; for everyone; each marked available, on request or planned | *new:* `/services/` |
| **Education** | free for universities, schools, students and pupils, with a way to apply for each | *new:* `/education/` |
| **UltraCanvas** | what it is, a chart from the demo, code, links | the existing UltraCanvas pages |
| **Ideas & plans** | six ideas, the plan as a picture, the status with dates | philosophy, plan, status, wish list |
| **About** | the company, support, questions, contact | *to write:* `/about-us/`; contact, investors, donation |

The three new pages can come later: until then their menu entries lead to the
sections of the homepage.

### Where the existing pages go

| Page | New place |
|---|---|
| `/ultrafiler/`, `/texter/`, `/ultramail/`, `/visualizer/`, `/memorizer/`, `/ultradesktop/`, `/programs/`, `/download-file/` | Products |
| `/artbox/`, `/chatbox/` | Products, renamed `/ultrapaint/` and `/chatcube/` with a redirect |
| `/coderbox/`, `/coderbox-2/` | Products, made into one page |
| `/local-ai/` | Hardware |
| `/ultracanvas/`, `-vs-other-gui`, `-insights`, `-libraries`, `-examples`, `-server-terminal`, `-document-file`, `-programmers-guide`, `/dependencies/`, `/module/`, `/fileloader-module/`, `/the-kernel/`, `/ultra-os/` (GitHub) | UltraCanvas |
| `/the-plan/`, `/status/`, `/wish-list/`, `/slogan/`, `/ultra-os-philisophies/` | Ideas & plans; the last one renamed `/philosophy/` with a redirect |
| `/about-us/`, `/open-source/`, `/investor/`, `/donation/`, `/contact-us/`, `/feedback/`, `/newsletter/` | About |
| `/ultramail-privacy/`, `/datenschutzerklarung-ultramail/` | footer, beside the site's own privacy policy and imprint |
| `/sample-page/`, `/my-page/`, `/2090-2/`, `/sankey-manual/`, `/hello-world/` | look through, then delete or keep out of search |

`/ultradesktop/` still says *Coming soon* and is not linked from the new page.

## To decide before it goes live

1. **Imprint and privacy policy.** Both pages have to be written and linked in
   the footer, and the privacy policy beside the newsletter's checkbox. The
   imprint needs the register number and the managing director's name.
2. **The education offer.** Decided on 2026-12-29: universities, schools,
   students and pupils (Studenten und Schüler) get all ULTRA OS software free:
   ULTRA OS PRO (€99), ULTRA OS Desktop (€49), CoderBox, UltraOffice and the store
   apps. The page says they apply by email from their school or university
   address, and that a pupil without one asks a teacher to write. Still to
   confirm: is that proof enough, may a university use the software for its
   administration, how does a free copy of a paid app reach the applicant, who
   answers the applications, and what does the privacy policy say about
   applications from children?

   CoderBox is available from February 2027 (decided on 2026-12-29); the page
   says so in the education and the UltraCanvas section. UltraOffice has no
   date yet and reads "when it is released". Neither is in UltraStore today.
   What the page says CoderBox can do follows
   [`Docs/CoderBox/README.md`](../../Docs/CoderBox/README.md): C, C++ and
   Pascal, not yet Python, Java or the others. UltraOffice is part of ULTRA OS
   PRO (€99) only, not of ULTRA OS Desktop (decided on 2026-12-29), and the
   comparison table says so. To decide: is it also sold on its own? It has no
   page on the site yet.
3. **The release dates.** *About 12/2026* for ULTRA OS Desktop is the current
   site's date and is over now.
4. **The services.** The site names tailored systems, OEM versions, programming,
   cloud storage and AI services. Which of them can be ordered today?
5. **Hardware prices** are the philosophy and local AI pages' figures, in US
   dollars; the current homepage names 300 and 900 euros for AI systems.
6. **Ultra AI Pool** is announced as *coming next*. Take the line out if it is
   not to be public yet.

## Putting it live

- **In WordPress:** rebuild the sections in Elementor from this page, or upload
  the folder and set it as the front page. The newsletter form posts to the
  plugin the site already uses; it was not tested with a real address.
- **Languages:** the current site translates through the GTranslate plug-in. A
  page outside WordPress does not have it.
- **Names:** the €99 version is *ULTRA OS PRO* (decided on 2026-12-29). *ULTRA
  OS* alone means the system and the project. The current site's price table
  still says *ULTRA OS* for it, and the pre-order shop has to use the new name
  on the same day.
- **Changing it later:** the number of apps stands in two places (*Fourteen*),
  the prices and the systems beside each app are UltraStore's, and *Status*
  lists the four latest dates.
