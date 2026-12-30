# HOTELeconference 2.00 NT and 1.09 DOS, ANNEX Globals 1.04 NT

26 DLLs by annex.com, Inc. (Randall R. Spangler), rebuilt from C, every one byte-identical to the original
(`cmp -s` exit 0): 12 of HOTELeconference NT, 4 of ANNEX Globals NT, 10 of HOTELeconference DOS.

    python3 build.py        # deletes .wine/ and all obj/, out/, ref/; builds; compares; exit 0 only when all are identical
    python3 -I compare.py   # the comparison alone, against fresh copies from the archives (-q: without the segments)
    python3 nt.py work anxhdice         # one NT module    (names: modules.py)
    python3 dos.py work ANXHDICE        # one DOS module

The full build takes 3 to 3.5 minutes.

**Do not publish or commit** any `LICENSE.H` or `LIC*.H` (product codes and constants of the vendor's activation check),
`ANXACT.C` (the check itself), `ref/`, `out/`, `obj/` (copies of the headers, vendor files) or `vendor/`.

## One step after the DOS link: the version stamp

**NT: nothing happens after TLINK32.** DOS: TLINK's output (`w2hotel-dos/obj/NAME/LINKED.DLL`) is the original less its
last 25 bytes, for all ten DLLs. Those bytes are a stamp by a lost tool of annex.com: the string `[[[DLLVERSION=n.nn]]]`,
a zero, a blank, and the version as two bytes. `tools/VERSTAMP.C` stands in, as in `../registry-gold-dos`: it finds the
version string in the DLL just linked, derives the record from it and appends it. It changes no byte of the linker's
output and holds no data of any DLL. Without this step the DOS DLLs would lack these 25 bytes and `cmp` would fail.

## Archives (only read)

| Archive | SHA-256 | Payload |
|---|---|---|
| `HOTELeconference - ANXHOTEL 2.00 NT.zip` | `22c407fc...` | `DISK1.Z`, InstallShield 3, files of 12 June 1998 |
| `ANNEX Globals - ANXGLOB 1.04 NT.zip` | `7ac53d66...` | `disk1.z`, InstallShield 3, release notes of 19 January 1999 |
| `HOTELeconference 1.09 [W2HOTEL].zip` | `52580109...` | `*.xx_`, compress(1) format, files of 7 February 1997 |

Evidence that they are Annex's own releases: texts, `FILE_ID.DIZ` and the strings of the modules name Annex or its author,
and no file names Elwynor. The hashes are in `compare.py`, which refuses other archives.

## Layout

- `anxhotel-nt/src`, `anxglob-nt/src`, `common/`: sources for NT. `w2hotel-dos/src`: sources for DOS (its own support files).
- `modules.py`: units of each module in link order, times, libraries. `nt.py`, `dos.py`: the two builds.
- `vendor/inc`: Worldgroup 3.00 NT headers; `vendor/lib`: import libraries, the files of `../../games/bingo-nt`. Hashes in
  `vendor/SHA256SUMS`, checked by `build.py`.
- `tools/`: the build needs `unpack`, `installz` (InstallShield 3), `genmsg` (message numbers from the `.MSG` files),
  `pecompare`, `necompare`, `ne` and `VERSTAMP.C`. The rest are aids for the analysis; some need capstone (see `tools/py`).
  `mkproduct.py` and `mkdospriv.py` wrote the `LIC*.H` from the originals without showing the values.
- `names/`: names of the fields of SDK structures, for `tools/pc.py`.

## Toolchain

| | NT | DOS |
|---|---|---|
| Compiler | Borland C++ 5.0 `BCC32` | Borland C++ 4.52 `BCC` |
| Linker | `TLINK32` `-Tpd -ap -c -m -V3.10` | TLINK 7.00 `/m /Twd /s /n` |
| Runs in | Wine, prefix `.wine/`, `winemenubuilder.exe=d` | DOSBox Staging |
| Flags | `FLAGS` in `nt.py` | `FLAGS` in `dos.py` |
| SDK | Worldgroup 3.00 NT | Worldgroup 2.00 DOS, Phar Lap 286 3.12 (`C0PHDLL`, `PHAPI`) |
| Clock | libfaketime | `DATE` and `TIME` of the emulated machine |

- Binaries and SDKs are read from `research/` (`nt-gsbl`, `dos-ico`, `wg200-patches`, `mbbs-62-td`) and libfaketime from
  `research/elwynor-rebuilds`.
- The clock matters: `__DATE__` and `__TIME__` are in the DLLs, and TLINK32 writes the link time into the header.
- `DATUTILS` (DOS `ANXHOTEL`, `ANXHGRAF`) is Galacticomm's file from the Major BBS 6.2 SDK; Worldgroup's own is newer.
- `dos.py` builds a module again when the emulated clock shows the second before the one that it was set to.

## The sources

Original: names of exported functions, message names (`.MSG`), strings. Ours: all other names, comments, file names and
the split into headers. `Original:` in a comment marks what looks like a mistake and is kept.

- No inline assembler. Byte escapes in strings are the IBM characters of cards and borders, and ANSI colors.
- `common/THUNK.C` (`ANXGLFIX` NT) has the codes of two instructions as constants: the program itself writes them into
  a routine of the server at run time.
- Arrays named `unused...` are locals that the original reserves and never uses.

## Not covered

The three programs in the archives, which aren't modules: `anxactio.EXE` (NT; exports and imports classes of actions),
`ANXHACVT.EXE` (DOS; converts the file of actions) and `ANXINST.EXE` (DOS; the installer). Nor `ANXHOTEL 1.92 NT` and the
other `ANXGLOB` archive in the same folder. The DLLs were compared, not run in a BBS.
