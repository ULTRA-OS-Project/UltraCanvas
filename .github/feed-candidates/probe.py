# Reads each candidate feed (country|language|name|address) the way a news card
# would, and where the address gives no headlines looks for one that does: the
# feeds the site's pages name, then the usual places. One line per candidate:
#   OK|FOUND|NONE | country | language | name | address | items | newest | title
import concurrent.futures as cf, datetime as dt, email.utils, glob, gzip, os, re, sys, threading
import urllib.error, urllib.parse, urllib.request
import xml.etree.ElementTree as ET

AGENT = "Mozilla/5.0 (compatible; UltraDesktop widgets)"
gates, lock = {}, threading.Lock()

def get(url, limit=3000000):
    host = urllib.parse.urlsplit(url).netloc
    with lock: gate = gates.setdefault(host, threading.Semaphore(2))   # two at a time per publisher
    with gate:
        url = urllib.parse.quote(url, safe=":/?&=%~+,;@#!$'()*")
        ask = urllib.request.Request(url, headers={"User-Agent": AGENT, "Accept": "*/*", "Accept-Encoding": "gzip"})
        try:
            with urllib.request.urlopen(ask, timeout=15) as r:
                body = r.read(limit)
                if r.headers.get("Content-Encoding") == "gzip" or body[:2] == b"\x1f\x8b":
                    try: body = gzip.decompress(body)
                    except Exception: pass
                return r.status, r.url, body
        except urllib.error.HTTPError as e: return e.code, url, b""
        except Exception as e: return type(e).__name__, url, b""

def local(tag): return tag.rsplit("}", 1)[-1].lower() if isinstance(tag, str) else ""

def when(text):
    text = (text or "").strip()
    try: d = email.utils.parsedate_to_datetime(text)
    except Exception:
        try: d = dt.datetime.fromisoformat(text.replace("Z", "+00:00"))
        except Exception: return None
    return d.date()

def read(body):
    """(items, newest date, first title) of a feed; None for anything else."""
    head = body[:3000].lower()
    if b"<rss" not in head and b"<feed" not in head and b"rdf" not in head: return None
    try: root = ET.fromstring(body.strip())
    except Exception: return None
    items = [e for e in root.iter() if local(e.tag) in ("item", "entry")]
    titles, dates = [], []
    for item in items:
        for part in item:
            name = local(part.tag)
            if name == "title" and "".join(part.itertext()).strip(): titles.append("".join(part.itertext()).strip())
            if name in ("pubdate", "published", "updated", "date"):
                d = when(part.text)
                if d and d <= dt.date.today() + dt.timedelta(days=2): dates.append(d)
    return (len(titles), max(dates, default=None), re.sub(r"\s+", " ", titles[0])[:70]) if titles else None

def named(page, base):
    text = page.decode("utf-8", "replace")
    out = []
    for tag in re.findall(r"<link\b[^>]*>", text):
        if re.search(r"application/(rss|atom)\+xml", tag):
            href = re.search(r"href=[\"']?([^\"' >]+)", tag)
            if href: out.append(href.group(1))
    for href in re.findall(r"<a\b[^>]*href=[\"']([^\"']+)", text):
        if re.search(r"(rss|/feed|atom|\.rdf|/api/z)", href, re.I): out.append(href)
    seen = []
    for href in out:
        full = urllib.parse.urljoin(base, href.replace("&amp;", "&"))
        if full.startswith("http") and "comment" not in full.lower() and full not in seen: seen.append(full)
    return seen

def look(line):
    country, language, name, address = line.split("|", 3)
    tried, notes = set(), []
    def feed(url):
        if url in tried: return None
        tried.add(url)
        status, final, body = get(url)
        got = read(body)
        if not got: notes.append(f"{status}")
        return got
    def say(kind, url, got): return " | ".join([kind, country, language, name, url, str(got[0]), str(got[1] or "-"), got[2]])
    got = feed(address)
    stale = None
    old = dt.date.today() - dt.timedelta(days=21)
    if got and (got[1] is None or got[1] >= old): return say("OK", address, got)
    if got: stale = say("STALE", address, got)
    at = urllib.parse.urlsplit(address)
    root = f"https://{at.netloc}"
    places = []
    for page in dict.fromkeys([address if not at.path.lower().endswith(("xml", "rss")) else root + "/", root + "/", root + "/rss", root + "/rssfeeds"]):
        status, final, body = get(page)
        if body and not read(body): places += named(body, final)
        if len(places) >= 8: break
    places = [p.replace("http://", "https://", 1) for p in dict.fromkeys(places)][:10]
    places += [root + p for p in ("/feed/", "/rss", "/rss.xml", "/feed", "/feeds/posts/default", "/arc/outboundfeeds/rss/?outputType=xml", "/?format=feed&type=rss", "/spip.php?page=backend")]
    for place in dict.fromkeys(places):
        got = feed(place)
        if got and (got[1] is None or got[1] >= old): return say("FOUND", place, got)
        if got and not stale: stale = say("STALE", place, got)
    return stale or " | ".join(["NONE", country, language, name, address, " ".join(notes[:6])])

if __name__ == "__main__":
    lines = []
    for path in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), sys.argv[1] if len(sys.argv) > 1 else "*.txt"))):
        lines += [l.strip() for l in open(path, encoding="utf-8") if l.strip()]
    with cf.ThreadPoolExecutor(40) as pool:
        for answer in pool.map(look, lines): print(answer, flush=True)
