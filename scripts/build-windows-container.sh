#!/bin/bash
# The part of build-windows-remote.sh that runs in the container on the Linux PC. Do not run it by hand.
# Usage: build-windows-container.sh <llvm-mingw folder> <version the programs must carry>
set -euo pipefail
TOOLS="$1"; VERSION="$2"
export PATH="$TOOLS/bin:$PATH"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WIN="$ROOT/Sources/OpenKey/win32/OpenKey"
WORK="$(mktemp -d)"; OUT="$ROOT/out"; mkdir -p "$OUT" "$WORK/inc"
fail() { echo "error: $*" >&2; exit 1; }

# Visual Studio on Windows finds <Urlmon.h>, Linux has urlmon.h: a one-line header for every name that differs only in its case.
HEADERS="$TOOLS/generic-w64-mingw32/include"
grep -rhoE '#include *<[^>]+>' "$WIN" "$ROOT/Sources/OpenKey/engine" | sed -E 's/.*<(.*)>/\1/' | sort -u | while read -r h; do
    l="$(tr 'A-Z' 'a-z' <<< "$h")"
    if [ "$h" != "$l" ] && [ ! -e "$HEADERS/$h" ] && [ -e "$HEADERS/$l" ]; then echo "#include <$l>" > "$WORK/inc/$h"; fi
done

# What Visual Studio puts in the program: Style.manifest + DeclareDPIAware.manifest + "asInvoker". One program can hold only one manifest,
# and without this one the windows look like Windows 95, are blurred on a sharp screen, and "Update" in a name makes Windows ask for an
# administrator.
cat > "$WORK/app.manifest" <<'X'
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0" xmlns:asmv3="urn:schemas-microsoft-com:asm.v3">
  <assemblyIdentity version="1.0.0.0" processorArchitecture="*" name="com.tuyenmai.openkey" type="win32"/>
  <description>Vietnamese Input Method.</description>
  <dependency><dependentAssembly>
    <assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0" processorArchitecture="*" publicKeyToken="6595b64144ccf1df" language="*"/>
  </dependentAssembly></dependency>
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>
    <requestedExecutionLevel level="asInvoker" uiAccess="false"/>
  </requestedPrivileges></security></trustInfo>
  <asmv3:application><asmv3:windowsSettings xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">
    <dpiAware>true</dpiAware>
  </asmv3:windowsSettings></asmv3:application>
</assembly>
X
echo '1 24 "app.manifest"' > "$WORK/manifest.rc"

# Resource files name their files with Windows' double backslashes; this is a copy of the sources, so it is changed in place.
sed -i -E '/ (RCDATA|ICON|BITMAP) /s#\\\\#/#g' "$WIN"/OpenKey/*.rc "$WIN"/OpenKeyUpdate/*.rc

FLAGS="-std=c++14 -O2 -DNDEBUG -DUNICODE -D_UNICODE -DWIN32 -D_WINDOWS -D_WIN32_WINNT=0x0A00 -DWINVER=0x0A00 -D__USE_MINGW_ANSI_STDIO=0 -fms-extensions -Wno-everything -ffunction-sections -fdata-sections -I$WORK/inc"
LIBS="-lcomctl32 -limm32 -lpsapi -lshell32 -lwinhttp -lcrypt32 -loleacc -lole32 -loleaut32 -luuid -lsapi -lshlwapi -lurlmon -lversion -lnormaliz -lwindowscodecs -luxtheme -lgdi32 -luser32 -ladvapi32 -lcomdlg32 -lwininet"
LINK="-municode -mwindows -static -s -Wl,--gc-sections"

# The lists of files come from the Visual Studio project, so a file added there is built here too.
included() { grep -oE "<$2 Include=\"[^\"]+" "$1" | cut -d'"' -f2 | tr '\\' '/' | tr -d '\r'; }

# program <project> <triple> <output name>
program() {
    local project="$1" cc="$2-w64-mingw32-clang++" rc="$2-w64-mingw32-windres" name="$3" dir="$WORK/$3" lib f
    mkdir -p "$dir/lib"
    # libraries named with capitals in "#pragma comment(lib, ...)"
    { grep -rhoE 'pragma comment\(lib, *"[^"]+' "$WIN/$project" || true; } | sed -E 's/.*"//; s/\.lib$//' | sort -u | while read -r lib; do
        f="$TOOLS/$2-w64-mingw32/lib/lib$(tr 'A-Z' 'a-z' <<< "$lib").a"
        if [ -e "$f" ]; then ln -sf "$f" "$dir/lib/lib$lib.a"; fi
    done
    cd "$WIN/$project"
    included "$project.vcxproj" ClCompile | xargs -P 6 -I{} sh -c \
        "$cc $FLAGS -I. -c '{}' -o '$dir/'\$(basename '{}' .cpp).o || { echo 'did not compile for $name: {}' >&2; exit 255; }" || fail "$name was not built"
    included "$project.vcxproj" ResourceCompile | while read -r f; do
        "$rc" -I "$WORK/inc" -c 65001 "$f" -O coff -o "$dir/$(basename "$f" .rc)-rc.o"
    done
    ( cd "$WORK" && "$rc" manifest.rc -O coff -o "$dir/manifest-rc.o" )
    # shellcheck disable=SC2086
    "$cc" $LINK -o "$OUT/$name" "$dir"/*.o -L"$dir/lib" $LIBS
}
program OpenKey x86_64 OpenKey64.exe & A=$!
program OpenKey i686 OpenKey32.exe & B=$!
wait $A || fail "OpenKey64.exe"
wait $B || fail "OpenKey32.exe"
program OpenKeyUpdate i686 OpenKeyUpdate.exe

# --- what came out -------------------------------------------------------------------------------------------------
check() { # <name> <machine>
    local exe="$OUT/$1" dlls
    grep -q "$2" <<< "$(llvm-readobj --file-headers "$exe")" || fail "$1 is not for $2"
    llvm-readobj --coff-resources "$exe" > "$WORK/res.txt"
    grep -q 'Type: MANIFEST' "$WORK/res.txt" || fail "$1 has no manifest"
    dlls="$(llvm-readobj --coff-imports "$exe" | sed -n 's/^ *Name: //p' | sort -fu)"
    # the compiler's own libraries are not on anybody's Windows
    if grep -qiE 'libc\+\+|libunwind|winpthread|libgcc|libstdc' <<< "$dlls"; then fail "$1 needs a library Windows does not have: $dlls"; fi
    echo "$1  $(stat -c %s "$exe") bytes  $2"
}
check OpenKey64.exe IMAGE_FILE_MACHINE_AMD64
check OpenKey32.exe IMAGE_FILE_MACHINE_I386
check OpenKeyUpdate.exe IMAGE_FILE_MACHINE_I386
for exe in OpenKey64.exe OpenKey32.exe; do
    # The dictionaries and the snippets are inside the program: compare every file Features.rc names with what the program holds.
    grep -oE 'RCDATA +"[^"]+' "$WIN/OpenKey/Features.rc" | cut -d'"' -f2 | sed 's/\\\\/\//g' | while read -r f; do
        python3 -I - "$OUT/$exe" "$WIN/OpenKey/$f" <<'P' || fail "$exe does not hold $f"
import sys
sys.exit(0 if open(sys.argv[2],'rb').read() in open(sys.argv[1],'rb').read() else 1)
P
    done
    python3 -I - "$OUT/$exe" "$VERSION" <<'P' || fail "$exe does not say version $VERSION"
import struct,sys
data=open(sys.argv[1],'rb').read(); at=data.find(struct.pack('<II',0xFEEF04BD,0x10000))
high,low=struct.unpack_from('<II',data,at+8)
found='%d.%d.%d'%(high>>16,high&0xffff,low>>16)
sys.exit(0 if at>0 and found==sys.argv[2] else 'the program says '+found)
P
done
cp "$ROOT/LICENSE" "$OUT/"
rm -rf "$WORK"
echo "the three programs are complete"
