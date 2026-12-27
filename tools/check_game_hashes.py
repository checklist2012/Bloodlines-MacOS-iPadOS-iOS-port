#!/usr/bin/env python3
"""Check all pinned DLL/ASI inputs before a lengthy local recompilation."""
import argparse
import hashlib
from pathlib import Path

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    args = parser.parse_args()
    root = args.game.resolve()
    if not root.is_dir():
        parser.error(f"not a directory: {root}")
    repo = Path(__file__).resolve().parents[1]
    modules = [line.strip() for line in (repo/"modules/modules.txt").read_text().splitlines()
               if line.strip() and not line.startswith("#")]
    allowed = {m: [] for m in modules}
    for line in (repo/"modules/hashes.txt").read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            digest, module = line.split()
            if module in allowed:
                allowed[module].append(digest)
    found = {m.casefold(): [] for m in modules}
    for candidate in sorted(root.rglob("*")):
        if candidate.suffix.lower() not in (".dll", ".asi") or not candidate.is_file():
            continue
        name = candidate.stem.casefold()
        if name in found:
            with candidate.open("rb") as stream:
                sha = hashlib.sha256()
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    sha.update(block)
                digest = sha.hexdigest()
            found[name].append((digest, candidate))
    failed = False
    for m in modules:
        matches = [(p, h) for wanted in allowed[m] for h, p in found[m.casefold()] if h == wanted]
        if matches:
            print(f"OK      {m:20} {matches[0][0].relative_to(root)}")
        else:
            failed = True
            print(f"MISSING {m}: no supported SHA-256")
            for h, p in found[m.casefold()]:
                print(f"        {h}  {p.relative_to(root)}")
    return int(failed)

if __name__ == "__main__":
    raise SystemExit(main())
