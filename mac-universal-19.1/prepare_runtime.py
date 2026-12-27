"""Stage pinned redistributable interpreters, Python extensions and licenses locally."""
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile

here = Path(__file__).resolve().parent
build = here.parent / "build"
cache = build / "downloads"
cache.mkdir(parents=True, exist_ok=True)
lock = (here / "runtime.lock.json").read_bytes()
target = build / "runtime-19.1"
if target.exists():
    if (target / "lock").read_bytes() != lock:
        raise SystemExit("Move the stale runtime-19.1 directory and rebuild.")
    raise SystemExit(0)

with tempfile.TemporaryDirectory(dir=build) as work:
    root = Path(work) / "runtime"
    for url, sha in json.loads(lock):
        name = url.rsplit("/", 1)[1].replace("%2B", "+")
        archive = cache / name
        if not archive.exists():
            temp = Path(work) / name
            subprocess.run(["curl", "--proto", "=https", "--proto-redir", "=https",
                            "-fsSL", "--retry", "2", "-o", str(temp), url], check=True)
            temp.rename(archive)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != sha:
            raise SystemExit("SHA256 mismatch: " + name)
        folder = root / ("x86_64" if "x86_64" in name else "arm64")
        (folder / "analysis").mkdir(parents=True, exist_ok=True)
        if name.endswith(".whl"):
            subprocess.run(["unzip", "-qo", archive, "-d", folder / "analysis"], check=True)
        else:
            subprocess.run(["tar", "-xzf", archive, "-C", folder], check=True)
    (root / "lock").write_bytes(lock)
    root.rename(target)
