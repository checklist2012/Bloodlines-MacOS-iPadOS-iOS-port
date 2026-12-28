#!/usr/bin/env python3
"""Install compatibility hooks into translated procedures of the pinned modules."""
import re
import sys
from pathlib import Path

HOOKS = {
    "client": [
        ("10106240", "client_MouseActivate", 0),
        ("10106290", "client_MouseDeactivate", 0),
        ("101067D0", "client_MouseAccumulate", 0),
        ("101068A0", "client_MouseApply", 4),
        ("10106410", "client_MouseFilter", 24),
        ("1016F1B0", "client_InventoryOpen", 4),
        ("1016F2C0", "client_InventoryClose", 0),
    ],
    "vampire": [
        ("1016BE10", "vampire_InventoryThink", 0),
        ("1016FED0", "vampire_InventoryPlaced", 0),
    ],
}


def wrap(root, module):
    paths = [root / (module + ".llasm"), *sorted(root.glob("seg*_*.llinc"))]
    sources = {p: p.read_text() for p in paths}
    for address, name, args in HOOKS[module]:
        pat = re.compile(r"^proc loc_" + address + r"[ \t]*$", re.M)
        matches = [(p, m) for p, s in sources.items() for m in pat.finditer(s)]
        if len(matches) != 1 or any("proc " + name + "Orig " in s for s in sources.values()):
            raise ValueError(f"{module}: unexpected layout at {address} ({name})")
        p, m = matches[0]
        wrapper = [f"proc loc_{address}", f"call bl_{name} $", "POP tmp1"]
        if args:
            wrapper.append(f"add esp, esp, {args}")
        wrapper += ["tcall tmp1", "endp", "", f"proc {name}Orig global c_{name}Orig"]
        if module == "vampire" and name == "vampire_InventoryPlaced":
            label = "loc_1073A2DC"
            if not any(re.search(r"^dlabel " + label + r"\b", s, re.M) for s in sources.values()):
                raise ValueError("vampire: inventory section count not found")
            wrapper = [*wrapper[:-1], "proc vampire_InventorySectionCount global c_vampire_InventorySectionCount",
                       f"load eax, {label}, 4", "POP tmp1", "tcall tmp1", "endp", "", wrapper[-1]]
        if module == "client" and name == "client_InventoryOpen":
            label = "loc_105E8588"
            if not any(re.search(r"^dlabel " + label + r"\b", s, re.M) for s in sources.values()):
                raise ValueError("client: inventory section count not found")
            wrapper = [*wrapper[:-1], "proc client_InventorySectionCount global c_client_InventorySectionCount",
                       f"load eax, {label}, 4", "POP tmp1", "tcall tmp1", "endp", "", wrapper[-1]]
        s = sources[p]
        sources[p] = s[:m.start()] + "\n".join(wrapper) + s[m.end():]
    for p, s in sources.items():
        p.write_text(s)


if __name__ == "__main__":
    try:
        wrap(Path(sys.argv[1]), sys.argv[2])
    except (OSError, ValueError, KeyError) as exc:
        sys.exit(f"gameplay bridge: {exc}")
    print("gameplay bridge: installed", sys.argv[2])
