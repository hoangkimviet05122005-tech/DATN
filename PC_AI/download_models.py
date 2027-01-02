"""Download fixed model revisions. Verify every file before replacing it."""
from pathlib import Path
import hashlib
import json
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor

ROOT = Path(__file__).resolve().parent


def valid(path, info):
    if not path.exists() or path.stat().st_size != info["size"]:
        return False
    if "sha256" in info:
        with path.open("rb") as stream:
            return hashlib.file_digest(stream, "sha256").hexdigest() == info["sha256"]
    blob = b"blob %d\0" % info["size"] + path.read_bytes()
    return hashlib.sha1(blob).hexdigest() == info["blob"]


def download(item):
    name, info = item
    path = ROOT / "models" / name
    path.parent.mkdir(exist_ok=True, parents=True)
    if valid(path, info):
        return
    tmp = path.with_suffix(path.suffix + ".part")
    print("Downloading", name, flush=True)
    for attempt in range(8):
        if valid(tmp, info):
            break
        resume = tmp.exists() and tmp.stat().st_size < info["size"]
        args = ["curl", "-fLsS", "--connect-timeout", "20", "--speed-limit", "1024",
                "--speed-time", "45", info["url"], "-o", str(tmp)]
        if resume:
            args.extend(["-C", "-"])
        result = subprocess.run(args)
        if result.returncode == 0:
            break
        time.sleep(min(2 ** attempt, 10))
    if not valid(tmp, info):
        raise ValueError("Wrong size or hash: " + name)
    tmp.replace(path)
    print("OK", name, flush=True)


if __name__ == "__main__":
    manifest = json.loads((ROOT / "models.json").read_text(encoding="utf8"))
    with ThreadPoolExecutor(5) as pool:
        list(pool.map(download, manifest.items()))
