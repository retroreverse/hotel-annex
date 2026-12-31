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

## Known Original Bugs & DOS/NT Notes

> Preserved verbatim to maintain byte-exactness (`cmp -s` exit 0) against the original binary.

- **Documented match-only forms, quirks & divergences (from original handoff/recovery docs):**
  - *One step after the DOS link: the version stamp:*
    - Binaries and SDKs are read from `research/` (`nt-gsbl`, `dos-ico`, `wg200-patches`, `mbbs-62-td`) and libfaketime from
    - The clock matters: `__DATE__` and `__TIME__` are in the DLLs, and TLINK32 writes the link time into the header.
    - `DATUTILS` (DOS `ANXHOTEL`, `ANXHGRAF`) is Galacticomm's file from the Major BBS 6.2 SDK; Worldgroup's own is newer.
  - *Summary & Verification Results:*
    - 8 standard modules (`LINGO.C`, `EXPLODE.C`, `SETCNF.C`, `CATASTRO.C`, `MSGRDR.C`, `DSKUTL.C`, `SPR.C`, `STZCPY.C`):
    - 2 `_TEXT` file-open counter overrides (`OPEN.C`, `CLOSE.C`):
    - `BCC -ml -zC_TEXT -d -O -Z -Ob -c -IB:\INCLUDE OPEN.C`

## Preservation & Rights Disclaimer

I claim **no ownership, copyright, or rights of any kind** over this software or this reconstructed source code. All rights remain with the original author(s) and rights holder(s).

This full decompilation is shared solely for historical preservation, education, bug fixing, and keeping decades-old software running on modern systems where the original source code is no longer publicly available. With modern LLMs, anyone can already decompile legacy binaries like this on their own—by sharing the finished reconstruction, I hope to save others from repeating the exact same compute-heavy experiments, wasting time, money, and electricity, and driving up power and GPU prices for everyone else.

- **If you are the original rights holder and lost your source code:** You are completely free to take this reconstruction and make it your own.
- **If you are the original rights holder and do not want this code hosted here:** Please contact me and I will gladly remove the reconstructed source code right away. If removed, I will replace it with a deterministic decompiler and script pipeline so that anyone who already owns an original binary can regenerate the code locally without needing an LLM—avoiding the wasted power, money, time, and hardware/energy cost of repeating the work.

## SDK Prerequisites (NT Build)

Worldgroup 3.x NT SDK import libraries (`wgserver.lib`, `galgsbl.lib`, `galme.lib`) are not redistributed in Git. Set `WG3_LIB` (or `WG3_SDK`) to your local Worldgroup 3.x NT SDK `lib/` directory—or generate them from your own `WGSERVER.DLL` / `GALGSBL.DLL` / `GALME.DLL` using Borland `IMPLIB.EXE`—before running `python3 build.py`.
