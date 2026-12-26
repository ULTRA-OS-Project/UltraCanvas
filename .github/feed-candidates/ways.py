# Temporary: every feed on the list asked for under two names with curl, whose library the widgets use too.
import concurrent.futures, re, subprocess, sys, threading, time, urllib.parse
NAMES = {"browser": "Mozilla/5.0 (compatible; UltraDesktop widgets)", "own": "UltraDesktop/1.0"}
ACCEPT = "Accept: application/json, application/rss+xml, application/atom+xml, text/xml, */*"
gates, lock = {}, threading.Lock()
def ask(url):
    with lock: gate = gates.setdefault(urllib.parse.urlsplit(url).netloc, threading.Semaphore(2))
    got = []
    with gate:
        for name, agent in NAMES.items():
            r = subprocess.run(["curl", "-sSL", "--compressed", "-m", "15", "-o", "/dev/null", "-w", "%{http_code}/%{size_download}",
                                "-A", agent, "-H", ACCEPT, url], capture_output=True, text=True)
            got.append(name + " " + r.stdout)
            time.sleep(1)
    return url + " | " + " | ".join(got)
text = open("Apps/UltraDesktop/ui/UltraDesktopNewsSources.cpp", encoding="utf-8").read()
urls = sorted(set(re.findall(r'"(https?://[^"]+)"', text)))
print("LIST", len(urls))
with concurrent.futures.ThreadPoolExecutor(32) as pool:
    for line in pool.map(ask, urls): print("WAY " + line, flush=True)
