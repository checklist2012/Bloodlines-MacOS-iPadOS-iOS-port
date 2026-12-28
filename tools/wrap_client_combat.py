#!/usr/bin/env python3
"""Wrap a verified client input entry in generated LLasm, not game binaries.
The pinned client layouts must expose the input function and suppression mask;
fail closed if a new binary or translator output does not match.
"""
import re
import sys
from pathlib import Path

ENTRY = "loc_10104460"
MASK = "loc_104D3E38"


def wrap(root):
    paths = [root / "client.llasm", *sorted(root.glob("seg*_*.llinc"))]
    sources = {p: p.read_text() for p in paths}
    if any("proc client_CombatBitsOrig " in s for s in sources.values()):
        raise ValueError("bridge is already installed")
    entry_pattern = re.compile(r"^proc " + ENTRY + r"[ \t]*$", re.M)
    matches = [(p, m) for p, s in sources.items() for m in entry_pattern.finditer(s)]
    if len(matches) != 1:
        raise ValueError(f"expected exactly one {ENTRY} procedure")
    if not any(re.search(r"^dlabel " + MASK + r"\b", s, re.M) for s in sources.values()):
        raise ValueError(f"missing suppression mask data label {MASK}")
    p, m = matches[0]
    source = sources[p]
    # Check references in the original function, including split basic blocks.
    tail = source[m.end():]
    blocks = re.finditer(r"^proc loc_([0-9A-F]+)\b", tail, re.M)
    limit = next((b.start() for b in blocks if int(b.group(1), 16) >= 0x101046E7), len(tail))
    region = tail[:limit]
    if MASK not in region:
        raise ValueError("input function does not reference the expected suppression mask")
    wrapper = f"""proc {ENTRY}
call bl_client_CombatBits $
POP tmp1
add esp, esp, 4
tcall tmp1
endp

proc client_CombatIgnore global c_client_CombatIgnore
mov eax, {MASK}
POP tmp1
tcall tmp1
endp

proc client_CombatBitsOrig global c_client_CombatBitsOrig"""
    p.write_text(source[:m.start()] + wrapper + source[m.end():])


if __name__ == "__main__":
    try:
        wrap(Path(sys.argv[1]))
    except (OSError, ValueError) as exc:
        sys.exit(f"client combat recovery: {exc}")
    print("client combat recovery: installed user-command bridge")
