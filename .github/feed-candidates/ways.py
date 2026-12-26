# Temporary: which part of a request makes a publisher refuse it. Each address is asked in several ways, one after
# the other, with curl, whose library the widgets use too.
import concurrent.futures, subprocess, sys, time
AGENT = "Mozilla/5.0 (compatible; UltraDesktop widgets)"
JSON = "Accept: application/json, application/rss+xml, application/atom+xml, text/xml, */*"
FEED = "Accept: application/rss+xml, application/atom+xml, application/xml;q=0.9, text/xml;q=0.9, */*;q=0.8"
WAYS = {
    "app": ["--http2", "--compressed", "-A", AGENT, "-H", JSON],
    "any": ["--http2", "--compressed", "-A", AGENT],
    "feed": ["--http2", "--compressed", "-A", AGENT, "-H", FEED],
    "h1": ["--http1.1", "--compressed", "-A", AGENT, "-H", JSON],
    "h1any": ["--http1.1", "--compressed", "-A", AGENT],
    "plain": ["--http2", "-A", AGENT, "-H", JSON],
    "name": ["--http2", "--compressed", "-A", "UltraDesktop/1.0", "-H", JSON],
    "h1name": ["--http1.1", "--compressed", "-A", "UltraDesktop/1.0"],
    "app2": ["--http2", "--compressed", "-A", AGENT, "-H", JSON],
}
def ask(url):
    got = []
    for name, way in WAYS.items():
        r = subprocess.run(["curl", "-sSL", "-m", "15", "-o", "/dev/null", "-w", "%{http_code}/%{http_version}/%{size_download}", *way, url],
                           capture_output=True, text=True)
        got.append(name + " " + r.stdout)
        time.sleep(1.5)
    return url + " | " + " | ".join(got)
urls = open(sys.argv[1]).read().split()
with concurrent.futures.ThreadPoolExecutor(16) as pool:
    for line in pool.map(ask, urls): print("WAY " + line, flush=True)
