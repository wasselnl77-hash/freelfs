#!/bin/bash
# INSIDE the chroot (called by colab-build.sh): a package that was built earlier (restored from Google
# Drive after a disconnect) goes into the build system and gets its stamp, exactly as if
# build/60-packages.sh had just built it.
#
#   chroot-restore.sh NAME    (the .flpkg is already in /.bootstrap/pkg/out)

set -euo pipefail
. "$(dirname "$0")/../config.sh"
. "$(dirname "$0")/../lib.sh"
chroot_env "$@"

name=${1:?usage: chroot-restore.sh NAME}
WORK=/.bootstrap/pkg
export FLPKG_LIBDIR=$WORK/flpkg-src
[ -x "$FLPKG_LIBDIR/flpkg" ] || die "flpkg is not built yet (run: FLFS_PKG_ONLY=1 build/60-packages.sh)"
pkgfile=$(ls "$WORK/out/$name"-[0-9]*.flpkg 2> /dev/null | tail -1) || true
[ -n "$pkgfile" ] || die "no package file for $name in $WORK/out"

groups=$(bash -c '. "$1/recipe"; printf "%s\n" "${groups[@]}"' _ "$FLFS_TOP/recipes/$name")
if echo "$groups" | grep -Eqx "desktop|live|buildtool|deferred"; then
	"$FLPKG_LIBDIR/flpkg" --config "$WORK/flpkg.conf" install -y --nodeps --unsigned "$pkgfile"
fi
touch "$FLFS_STAMPS/pkg-$name"
msg "restored $name from $(basename "$pkgfile")"
