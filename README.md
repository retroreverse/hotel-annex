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

## Known Original Bugs & DOS/NT Divergences (For Future Light-Patch Pass)

> Kept verbatim in this repository to preserve byte-exactness (`cmp -s` exit 0). Planned for cleanup in a future light-patch branch.

- **DOS→NT uppercase type macros / search-and-replace artifacts:** Uses `CHAR, INT, LONG, SHORT, UCHAR, UINT, ULONG, USHORT` (often from lazy DOS 16-bit `int`/`long` → NT Win32 search-and-replace porting).
- **Documented match-only forms, quirks & divergences (from original handoff/recovery docs):**
  - *One step after the DOS link: the version stamp:*
    - Binaries and SDKs are read from `research/` (`nt-gsbl`, `dos-ico`, `wg200-patches`, `mbbs-62-td`) and libfaketime from
    - The clock matters: `__DATE__` and `__TIME__` are in the DLLs, and TLINK32 writes the link time into the header.
    - `DATUTILS` (DOS `ANXHOTEL`, `ANXHGRAF`) is Galacticomm's file from the Major BBS 6.2 SDK; Worldgroup's own is newer.
  - *Summary & Verification Results:*
    - 8 standard modules (`LINGO.C`, `EXPLODE.C`, `SETCNF.C`, `CATASTRO.C`, `MSGRDR.C`, `DSKUTL.C`, `SPR.C`, `STZCPY.C`):
    - 2 `_TEXT` file-open counter overrides (`OPEN.C`, `CLOSE.C`):
    - `BCC -ml -zC_TEXT -d -O -Z -Ob -c -IB:\INCLUDE OPEN.C`

