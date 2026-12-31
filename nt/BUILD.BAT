@echo off
rem Native Windows NT build script for HOTELeconference 2.00 NT & ANNEX Globals 1.04 NT
rem Override toolchain/SDK paths via environment variables before invoking:
rem   SET BC=C:\BC5
rem   SET WG3INC=vendor\inc
rem   SET WG3LIB=vendor\lib
rem   SET MSGINC=obj

if "%BC%"=="" set BC=C:\BC5
if "%WG3INC%"=="" set WG3INC=vendor\inc
if "%WG3LIB%"=="" set WG3LIB=vendor\lib
if "%MSGINC%"=="" set MSGINC=obj

set CC=%BC%\BIN\BCC32.EXE
set LINK=%BC%\BIN\TLINK32.EXE
set IMPLIB=%BC%\BIN\IMPLIB.EXE
set CFLAGS=-c -w -w-pro -w-sig -w-par -w-aus -3 -a8 -WM -D_RTLDLL -DGCWINNT -d -K -k-

if not exist obj mkdir obj
if not exist out mkdir out
if not exist out\anxhotel mkdir out\anxhotel
if not exist out\anxglob mkdir out\anxglob

echo Building import libraries from .DEF...
%IMPLIB% obj\GALME.LIB src\common\GALME.DEF
%IMPLIB% obj\GALALIAS.LIB src\common\GALALIAS.DEF

echo Building anxhotel.DLL...
for %%U in (ANXLOALK ANXGFLNK ANXACT ANXFE2) do (
  %CC% %CFLAGS% -Isrc\common -Isrc\anxhotel -I%MSGINC% -I%WG3INC% -I%BC%\INCLUDE -oobj\%%U.OBJ src\common\%%U.C
  if errorlevel 1 goto fail
)
for %%U in (ANXHOTEL ANXHEDIT ANXHAPI) do (
  %CC% %CFLAGS% -Isrc\anxhotel -Isrc\common -I%MSGINC% -I%WG3INC% -I%BC%\INCLUDE -oobj\%%U.OBJ src\anxhotel\%%U.C
  if errorlevel 1 goto fail
)
%LINK% -Tpd -ap -c -m -V3.10 %BC%\LIB\C0D32.OBJ obj\ANXLOALK.OBJ obj\ANXGFLNK.OBJ obj\ANXACT.OBJ obj\ANXFE2.OBJ obj\ANXHOTEL.OBJ obj\ANXHEDIT.OBJ obj\ANXHAPI.OBJ,out\anxhotel\anxhotel.DLL,obj\anxhotel.MAP,%BC%\LIB\CW32MTI.LIB %BC%\LIB\IMPORT32.LIB %WG3LIB%\wgserver.lib %WG3LIB%\galgsbl.lib
if errorlevel 1 goto fail

echo Building anxglob.DLL...
for %%U in (ANXLOALK ANXACT) do (
  %CC% %CFLAGS% -Isrc\common -Isrc\anxglob -I%MSGINC% -I%WG3INC% -I%BC%\INCLUDE -oobj\%%U.OBJ src\common\%%U.C
  if errorlevel 1 goto fail
)
for %%U in (ANXGLOB ANXGENLK) do (
  %CC% %CFLAGS% -Isrc\anxglob -Isrc\common -I%MSGINC% -I%WG3INC% -I%BC%\INCLUDE -oobj\%%U.OBJ src\anxglob\%%U.C
  if errorlevel 1 goto fail
)
%LINK% -Tpd -ap -c -m -V3.10 %BC%\LIB\C0D32.OBJ obj\ANXGLOB.OBJ obj\ANXLOALK.OBJ obj\ANXGENLK.OBJ obj\ANXACT.OBJ,out\anxglob\anxglob.DLL,obj\anxglob.MAP,%BC%\LIB\CW32MTI.LIB %BC%\LIB\IMPORT32.LIB %WG3LIB%\wgserver.lib %WG3LIB%\galgsbl.lib obj\GALALIAS.LIB
if errorlevel 1 goto fail

echo Build succeeded. For full 16-DLL deterministic build and verification, use: python3 build.py
goto end

:fail
echo Build failed.
exit /b 1

:end
