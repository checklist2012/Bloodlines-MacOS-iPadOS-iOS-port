# Python and missing combat items: audit (2026-12-28)

Reference: [vampire-decomp, 73653f2](https://github.com/otonomy/vampire-decomp/tree/73653f2).
This is an external analysis reference only; no reconstructed game code or assets
are included in the port.

- The reference covers the original 1.2 server and client modules, not the
  embedded interpreter or engine. Patch binaries may differ. Do not transplant
  its addresses or C++ implementations into the port's AOT pipeline.
- The server's player initialization and base combat-item provisioning
  (player.cpp and BaseCombatCharacter.cpp) create fists in native game code.
  Missing fists can therefore be a state/initialization issue, not just input.
- PyServerSystem.cpp shows level script discovery via the active game directory,
  Python library path and level modules. Failed imports can prevent scripted
  initialization. That does not prove a specific Python error caused missing fists.
- The port already reports a creation-related SystemError in PORTING_LOG.md.
  The original analysis links that particular error to a console command queued
  through ccmd; it is not evidence that all Python execution fails.
- New compatibility behavior: read-only fallback for missing UP source scripts
  and directories, with mod source and compiled scripts taking precedence.
  Disable with BL_PYTHON_BASE_FALLBACK=0 for comparison. No original files edited
  by this fallback. No automatic item grants, cheat flags or changes to story logic.
- The virtual Python DLL location is Bin. A bounded startup/guest-output audit
  and one gameplay interpreter probe report loaded module/global presence.
  BL_PYTHON_TRACE=1 enables more output; BL_PYTHON_PROBE=0 disables the probe.
  On iOS, verbose-log.txt in Documents enables additional output.
- Compass uses borrowed dictionary references and skips an uninitialized
  interpreter or existing exception. The DirectInput buffer reserves space for
  button edges under high-rate motion.
- Verify independently on Mac/iPad: start a new game with the correct UP,
  check whether Unarmed is in inventory, try Fire/Alt/Feed. For a broken save,
  the diagnostic command `give item_w_fists` has helped players in this
  [Steam thread](https://steamcommunity.com/app/2600/discussions/0/615085406671156604/).
  If it restores combat, inspect player initialization rather than binding defaults.
- Host-side unit checks cover path selection and precedence. Full AOT linking,
  save/gameplay compatibility and performance must be measured on Apple devices.
