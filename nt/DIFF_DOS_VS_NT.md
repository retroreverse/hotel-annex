# DOS vs. NT Differences — HOTELeconference & ANNEX Globals

This document summarizes the architectural, toolchain, data-structure, and module-level differences between **HOTELeconference 1.09 DOS** (`W2HOTEL`, Worldgroup 2.00 DOS, 7 Feb 1997) and **HOTELeconference 2.00 NT** (12 Jun 1998) + **ANNEX Globals 1.04 NT** (19 Jan 1999) by annex.com, Inc. (Randall R. Spangler), and declares the verified exactness tier for each NT DLL.

## 1. Exactness Tier Declaration (All 16 NT DLLs)

All **16 NT DLLs** (12 HOTELeconference 2.00 NT + 4 ANNEX Globals 1.04 NT) achieve **Tier 1 — Whole-File Exact (`cmp -s` exit 0)** against the untouched InstallShield 3 distribution binaries, with zero inline assembly and zero post-link patches.

| Product | Module | Output DLL | Size (B) | Tier | SHA-256 |
|---|---|---|---:|---|---|
| HOTELeconference 2.00 NT | `anxhotel` | `anxhotel.DLL` | 94,208 | **Tier 1** | `74cad98923f166e0eec8d2cae4af1cf07394f45ebfd70eda9fa6669c9f024c1d` |
| HOTELeconference 2.00 NT | `anxhacts` | `anxhacts.DLL` | 40,960 | **Tier 1** | `18d211ec589b85d1f714a76444471018f447de9a9b6bd8f157d79d9febc5fc88` |
| HOTELeconference 2.00 NT | `anxfed2` | `anxfed2.DLL` | 32,768 | **Tier 1** | `3b770909987584e9315af0055acb5508fdb97f13df3d272d747b6ca1d67f15f3` |
| HOTELeconference 2.00 NT | `anxhgraf` | `anxhgraf.DLL` | 24,576 | **Tier 1** | `936e3a950347b71c413de14b453efe6498f1081ebe6efe4b19a0d8ecac899584` |
| HOTELeconference 2.00 NT | `anxhsoli` | `anxhsoli.DLL` | 24,576 | **Tier 1** | `2b433860b3cae2f3830176837ccbf18dade829a89fc08b68521d9aa175542215` |
| HOTELeconference 2.00 NT | `anxhonel` | `anxhonel.DLL` | 20,480 | **Tier 1** | `ecf11b62f327224645709d903cb9426c1bfb22c09792c239fffc4b7ed970a8ae` |
| HOTELeconference 2.00 NT | `anxhsbox` | `anxhsbox.DLL` | 20,480 | **Tier 1** | `13df4551344dd0fc684801ec9a9320cf49d4aeee63187f2aee1fe8ed0c9a5fd7` |
| HOTELeconference 2.00 NT | `anxhyaht` | `anxhyaht.DLL` | 20,480 | **Tier 1** | `efc34904228e3fd8a332bf2f55fa50618207da97928efafad876afc06601f3a8` |
| HOTELeconference 2.00 NT | `anxh8bal` | `anxh8bal.DLL` | 16,384 | **Tier 1** | `5695bbbb596a01965b5cdced8d63c3c4b44cdd706646aff977617fa0250b0f78` |
| HOTELeconference 2.00 NT | `anxhdice` | `anxhdice.DLL` | 16,384 | **Tier 1** | `3ee91cbf6fedd0f70622d58d240a2ec98236f03cae4a42a1abdb7b96b8271add` |
| HOTELeconference 2.00 NT | `anxhfolo` | `anxhfolo.DLL` | 16,384 | **Tier 1** | `cd093e116deb18a9f1fdb0ffda0a0ed02bf2ed95d98c394ebd220a15b57e6175` |
| HOTELeconference 2.00 NT | `anxglfix` | `anxglfix.DLL` | 12,288 | **Tier 1** | `9d2eaef06ed65aeb19a4469ced940d9e53750af87d442caa088ab8636f3f0a62` |
| ANNEX Globals 1.04 NT | `anxglob` | `anxglob.DLL` | 65,536 | **Tier 1** | `0b6ab7304f703d608f22baf0ed78090eaac547508d0b556370a73bd2419ac30f` |
| ANNEX Globals 1.04 NT | `anxteleg` | `anxteleg.DLL` | 20,480 | **Tier 1** | `dc6e65017d6ec01d6e621c7ce989007bedddac7e5342437f8d0cd34a106e96b0` |
| ANNEX Globals 1.04 NT | `anxunote` | `anxunote.DLL` | 20,480 | **Tier 1** | `4d5c0207c677c5740c516ff69895888d4777ed73c7b6119a300317c50e7c03a0` |
| ANNEX Globals 1.04 NT | `glfix` | `anxglfix.DLL` | 12,288 | **Tier 1** | `9d2eaef06ed65aeb19a4469ced940d9e53750af87d442caa088ab8636f3f0a62` |

Note: The standalone utility `anxactio.EXE` (NT actions import/export CLI tool) is not a BBS DLL module and is outside the 16-DLL module scope.

## 2. Toolchain & Binary Format Differences

| Aspect | DOS (`W2HOTEL` 1.09) | NT (`ANXHOTEL` 2.00 / `ANXGLOB` 1.04) |
|---|---|---|
| Target format | 16-bit NE DLL (Phar Lap 286\|DOS-Extender 3.12) | 32-bit Win32 PE DLL (Worldgroup 3.00 NT) |
| Compiler | Borland C++ 4.52 (`BCC`) | Borland C++ 5.0 (`BCC32`, Aug 1996) |
| Linker | `TLINK` 7.00 (`/m /Twd /s /n`) | `TLINK32` (`-Tpd -ap -c -m -V3.10`) |
| Flags | `-2 -P-c -d -mh! -h -Tt -O -DTSC_C -DPHARLAP -K -c -Ob -Oe -Os -k- -Ol -Op -g0 -w-` | `-c -w -w-pro -w-sig -w-par -w-aus -3 -a8 -WM -D_RTLDLL -DGCWINNT -d -K -k-` |
| Startup & RTL | `C0PHDLL`, `PHAPI`, `GALIMP`, `GSBLIMP` | `C0D32.OBJ`, `CW32MTI.LIB`, `IMPORT32.LIB`, `wgserver.lib`, `galgsbl.lib` (+ `GALME.LIB` for `anxfed2`, `GALALIAS.LIB` for `anxglob`) |
| Post-link trailer | Appends 25-byte `[[[DLLVERSION=n.nn]]]\0 <ver>` record via `VERSTAMP` | **None** — `TLINK32` output is final and byte-exact |
| Export DLL name case | NE module name | PE `.edata` DLL name is case-sensitive (`anxglfix.DLL`, `anxteleg.DLL` lowercase stem) |

## 3. Module & Feature Additions in NT

- **New NT-only HOTELeconference add-ons:** `anxh8bal.DLL` (Magic 8-Ball) and `anxhsbox.DLL` (Shoutbox / Soundbox) do not exist in DOS 1.09.
- **New NT-only ANNEX Globals suite:** `anxglob.DLL` (v1.04, 14 exports), `anxteleg.DLL`, and `anxunote.DLL` (plus shared `anxglfix.DLL`) are NT-only products with no DOS 1.09 counterpart in `W2HOTEL`.
- **Full-screen editor upgrade:** DOS `ANXFEDIT.DLL` + `FELINK.C` was replaced by `anxfed2.DLL` + `ANXFE2.C` (linking `GALME.LIB` for `_fixadr`).
- **Support unit changes:**
  - DOS `ANXHOTEL` and `ANXHGRAF` statically linked Galacticomm's MBBS 6.2 `DATUTILS.C`; NT no longer needs `DATUTILS.C`.
  - NT free add-ons link `NOREG.C` (no separate product registration code) in addition to `ANXLOALK`, `ANXGFLNK`, `HOTLINK`, `ANXACT`.
  - NT `anxglob.DLL` uses `ANXGENLK.C` instead of `ANXGFLNK.C`.

## 4. Data-Structure, Type & API Changes (`HOTEL.H` and `ANXGLFIX`)

1. **Explicit Worldgroup 3.x portable types (`-a8` 32-bit alignment):**
   - DOS used bare `int` (16-bit), `long` (32-bit), and `char`.
   - NT uses Worldgroup 3.x typedefs (`USHORT`, `SHORT`, `INT`, `LONG`, `ULONG`, `CHAR`, `GBOOL`, `VOID`) so room numbers, region numbers, flags, and Btrieve fields keep exact widths under 32-bit `BCC32`.
2. **Database schema & buffer expansion (`ANXHRMS2.DAT` / `ANXHUSR2.DAT` / `ANXHENV2.DAT`):**
   - `USERSIZ` increased from `30` (DOS) to `32` (NT).
   - `TEXTSIZ` increased from `2002` (DOS) to `4000` (NT); `NEWSSIZ` (`1900`) and `NMACRO` (`8`) user macros were removed from `struct options`.
   - `struct room` directly backs `ANXHRMS2.DAT` in NT (DOS wrapped it in `struct roomrec` with a 6-byte Btrieve key prefix and 86-byte spare tail).
   - Legacy 1.x room bitflags (`NOMEN`, `NOWOMEN`, `DARK`, `MASQ`, `NONAME`) were renamed `OLD*` and migrated to room-type strings; `LONGDESC` was fixed from 16-bit signed `(1<<15)` to `0x8000L`.
   - `struct info` gained `SHORT spare2` and `struct options` dropped `char version` / `HASVERSION` in favor of `SHORT spare`.
3. **Hook & callback signature updates:**
   - `HotelAddHook` callback changed from `int (*rou)(long, int, char *)` to `INT (*rou)(LONG, SHORT, CHAR *)`.
   - `HotelCaptureRoomInput` / `HotelCaptureCycles` callbacks return `SHORT` (and `HotelCaptureRoomInput` returns `VOID *`).
   - `HotelMoveUser` returns `GBOOL` instead of `int`.
4. **Runtime hooking in `anxglfix.DLL` (`THUNK.C`):**
   - On NT, `anxglfix.DLL` adds `THUNK.C` / `THUNK.H`, which installs a 7-byte packed x86 `CALL DWORD PTR [target]; RET` patch (`struct jumpcode`) in memory to intercept a server routine at runtime.
