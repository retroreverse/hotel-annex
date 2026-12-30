# HOTELeconference & ANNEX Globals (`26 DLLs (10 DOS + 16 NT)`)

Unified MajorBBS / Worldgroup source repository (DOS + NT + support utilities).

## Status Summary

| Field | Value |
|---|---|
| **Module / Game** | HOTELeconference & ANNEX Globals |
| **DLL / Binary ID(s)** | `26 DLLs (10 DOS + 16 NT)` |
| **Version(s)** | 1.09 (DOS) / 2.00 + ANNEX 1.04 (NT) |
| **DOS Platform** | Yes (BC++ 4.52 NE16) |
| **NT Platform** | Yes (BC++ 5.0 PE32) |
| **DOS Byte-Exact** | Whole-DLL Exact (all 10) |
| **NT Byte-Exact** | Whole-DLL Exact (all 16) |
| **Humanization** | Full |
| **Source Unification** | Already unified single `src/` with `#ifdef` (DOS + NT) |
| **Support Utilities** | `ANXINST.EXE` v1.06 (byte-exact) |

## Build & Verification

```bash
python3 build.py                 # build & verify all targets (DOS, NT, utils)
python3 build.py --target dos    # DOS only (or BUILD_TARGET=dos)
python3 build.py --target nt     # NT only  (or BUILD_TARGET=nt)
python3 build.py --target utils  # support utilities only
```

Original per-target handoff and recovery notes are preserved in `dos/`, `nt/`, `utils/`, or `docs/`.
