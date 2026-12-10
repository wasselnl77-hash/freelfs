#!/bin/bash
# Colab heavy-build kit, last step (on the laptop): take the packages built on Colab (the
# out-YYYYMMDD folder downloaded from Google Drive), check them, and put them into the build system
# as if build/60-packages.sh had built them here.
#
#   build/colab/import-from-colab.sh DIR [--dry-run]
#
# What it does:
#   1. verifies SHA256SUMS (when the folder has it) and that flpkg can read every .flpkg;
#   2. copies the packages into the chroot's /.bootstrap/pkg/out (older files of the same name go);
#   3. installs those of group desktop/live/buildtool/deferred into the chroot, dependencies first,
#      like build_one in 60-packages.sh does;
#   4. writes the stamps pkg-NAME (so a full 60-packages.sh run does not rebuild them) and removes the
#      p.9-* stamps (so the repo and the image root are made again);
#   5. prints what to run next. It does NOT rebuild the repo or the image.

set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$here/../.." && pwd)
WORK=${FLFS_WORK:-$HOME/freelfs-work}
ROOTFS=${FLFS_ROOTFS:-$WORK/rootfs-x86_64}

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
msg() { printf '==> %s\n' "$*"; }

dir=${1:-}
dry=0
[ "${2:-}" != --dry-run ] || dry=1
[ -n "$dir" ] && [ -d "$dir" ] || die "usage: import-from-colab.sh DIR_WITH_FLPKG_FILES [--dry-run]"
dir=$(cd "$dir" && pwd)
[ "$EUID" -ne 0 ] || die "run this as your normal user"
[ -z "${FLFS_IN_CHROOT:-}" ] || die "run this on the host"
[ -e "$ROOTFS/.bootstrap/stamps/10.3-kernel" ] || die "no build system in $ROOTFS"

shopt -s nullglob
files=("$dir"/*.flpkg)
[ ${#files[@]} -gt 0 ] || die "no .flpkg files in $dir"
msg "${#files[@]} package files: $(printf '%s ' "${files[@]##*/}")"

if [ -f "$dir/SHA256SUMS" ]; then
	msg "checking SHA256SUMS"
	( cd "$dir" && sort -u SHA256SUMS | sha256sum -c --quiet ) || die "checksum mismatch: a download is damaged, fetch the folder again"
else
	echo "warning: no SHA256SUMS in $dir, skipping the checksum test" >&2
fi

# The files go into a staging directory inside the chroot; one chroot call does the rest (flpkg is there).
stage=$ROOTFS/.bootstrap/pkg/colab-in
rm -rf "$stage"
mkdir -p "$stage"
cp -f "${files[@]}" "$stage/"
trap 'rm -rf "$stage"' EXIT

inner=$(cat <<'INNER'
set -euo pipefail
WORK=/.bootstrap/pkg
FLPKG_LIBDIR=$WORK/flpkg-src
export FLPKG_LIBDIR
FLPKG="$FLPKG_LIBDIR/flpkg --config $WORK/flpkg.conf"
[ -x "$FLPKG_LIBDIR/flpkg" ] || { echo "error: flpkg is not built in the chroot (run ./build/60-packages.sh once)"; exit 1; }
STAMPS=/.bootstrap/stamps
TOP=/.bootstrap/freelfs

# 1. every file must be a readable package; collect name and groups
names=()
declare -A file group
for f in $WORK/colab-in/*.flpkg; do
	info=$($FLPKG info -f "$f") || { echo "error: flpkg cannot read $f"; exit 1; }
	n=$(echo "$info" | awk -F': ' '$1 ~ /^Name/ {print $2; exit}')
	v=$(echo "$info" | awk -F': ' '$1 ~ /^Version/ {print $2; exit}')
	g=$(echo "$info" | awk -F': ' '$1 ~ /^Groups/ {print $2; exit}')
	[ -n "$n" ] || { echo "error: no package name in $f"; exit 1; }
	echo "ok: $n $v (groups: ${g:-none})"
	names+=("$n"); file[$n]=$f; group[$n]=$g
done

# 2. order: each package after what it depends on (among these)
order=$(
	for r in "${names[@]}"; do
		echo "$r $r"
		for d in $(bash -c '. "$1/recipe"; printf "%s\n" "${depends[@]}" "${makedepends[@]}"' _ "$TOP/recipes/$r" 2> /dev/null); do
			d=${d%%[<>=]*}
			case " ${names[*]} " in *" $d "*) echo "$d $r" ;; esac
		done
	done | tsort
)
[ "${DRY:-0}" != 1 ] || { echo "dry run: would install in this order: $(echo $order)"; exit 0; }

for n in $order; do
	rm -f "$WORK/out/$n"-[0-9]*.flpkg
	cp -f "${file[$n]}" "$WORK/out/"
	if echo "${group[$n]}" | grep -Eq '(^|[ ,])(desktop|live|buildtool|deferred)($|[ ,])'; then
		$FLPKG install -y --nodeps --unsigned "$WORK/out/$(basename "${file[$n]}")"
	fi
	touch "$STAMPS/pkg-$n"
done
rm -f "$STAMPS"/p.9-*
echo "imported: $(echo $order)"
INNER
)

msg "checking and installing inside the chroot"
DRY=$dry flock "$WORK/.rootfs.lock" "$TOP/build/chroot.sh" /bin/bash -c "export DRY=$dry; $inner"

[ "$dry" -eq 0 ] || { msg "dry run done, nothing changed"; exit 0; }
cat <<NEXT

==> Imported. Next (one at a time, each under the lock, on a quiet host):
    1. repo + image root (the other packages keep their stamps, only the p.9 steps run):
         flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/60-packages.sh
    2. the disk image:   flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/50-image.sh
    3. the live ISO:     flock ~/freelfs-work/.rootfs.lock ./build/gentle.sh ./build/53-iso.sh
       (a twin for QEMU tests: set FLFS_DEV_ROOT=1 for steps 1 to 3; never publish a twin)
    Then test on an Intel machine: iris/anv in "vulkaninfo --summary" and "glxinfo -B"
    (docs/HARDWARE.md), and bump the repo (build/70-repo.sh, build/70-publish-repo.sh) only after an OK.
NEXT
