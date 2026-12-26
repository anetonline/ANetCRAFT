#!/usr/bin/env bash
set -euo pipefail

# Packages one archive per platform from the shippable build-*/
# directories. Run from the repo root after building whichever
# targets you want packaged -- a target whose build directory doesn't
# exist is skipped, not an error, so this also works for a partial
# release. Adapted directly from rdq3_opendoors/util/make_release.sh.

VER="${1:-anetcraft_release}"
RELROOT="release/$VER"
rm -rf "$RELROOT"
mkdir -p "$RELROOT"

package_platform() {
    local platform="$1" builddir="$2" gamebin="$3" archive_ext="$4"
    if [ ! -f "$builddir/$gamebin" ]; then
        echo "Skipping $platform (no $builddir/$gamebin)"
        return
    fi
    local pkgname="${VER}_${platform}"
    local pkgdir="$RELROOT/$pkgname"
    mkdir -p "$pkgdir/docs"

    cp -f "$builddir/$gamebin" "$pkgdir/"
    cp -f README.md "$pkgdir/" 2>/dev/null || true
    cp -f docs/*.md docs/*.txt "$pkgdir/docs/" 2>/dev/null || true
    # Per-platform FILE_ID.DIZ, same reasoning as RDQ3's own script:
    # some BBS auto-file-tagging scanners only look at the archive's
    # true root, not inside the packaged subfolder.
    local diz="FILE_ID.DIZ.$platform"
    [ -f "$diz" ] || diz="FILE_ID.DIZ"
    cp -f "$diz" "$pkgdir/FILE_ID.DIZ" 2>/dev/null || true
    cp -f "$diz" "$RELROOT/FILE_ID.DIZ" 2>/dev/null || true

    ( cd "$RELROOT" && case "$archive_ext" in
        tar.gz) tar -czf "$pkgname.tar.gz" "$pkgname" "FILE_ID.DIZ" ;;
        zip) zip -qr "$pkgname.zip" "$pkgname" "FILE_ID.DIZ" ;;
      esac )
    echo "Packaged $RELROOT/$pkgname.$archive_ext"
}

package_platform "linux-x64-static" "build-static" "anetcraft"     "tar.gz"
package_platform "linux-arm64-pi"   "build-pi"     "anetcraft"     "tar.gz"
package_platform "win64"            "build-win"    "anetcraft.exe" "zip"
package_platform "win32"            "build-win32"  "anetcraft.exe" "zip"

rm -f "$RELROOT/FILE_ID.DIZ"
echo "Release archives prepared under $RELROOT/"
