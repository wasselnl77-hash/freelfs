#!/bin/bash
# Build recipes in the unpacked Colab builder, one after the other, and save every result to Google
# Drive at once. Resumable: after a disconnect run it again (also on a fresh runtime with a new
# bundle unpack): packages already in the Drive folder are restored, not rebuilt.
#
#   colab-build.sh RECIPE...
#
# Environment:
#   BUILDER      /content/freelfs     unpacked bundle (rootfs/ repo/ logs/)
#   DRIVE_OUT    where results are copied (a Drive folder like /content/drive/MyDrive/freelfs-colab/out-DATE);
#                empty = do not copy
#   JOBS_HEAVY, JOBS_LIGHT   parallel jobs (default: all CPUs)
#   FORCE=1      rebuild even if the package already exists
#   COLAB_MODE, COLAB_ROOTLESS   see colab-chroot.sh

set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
BUILDER=${BUILDER:-/content/freelfs}
DRIVE_OUT=${DRIVE_OUT:-}
JOBS_HEAVY=${JOBS_HEAVY:-$(nproc)}
JOBS_LIGHT=${JOBS_LIGHT:-$(nproc)}
R=$BUILDER/rootfs
REPO=$BUILDER/repo
LOGS=$BUILDER/logs
OUT=$R/.bootstrap/pkg/out
STAMPS=$R/.bootstrap/stamps
export BUILDER FLFS_JOBS_HEAVY=$JOBS_HEAVY FLFS_JOBS_LIGHT=$JOBS_LIGHT

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
msg() { printf '==> %s\n' "$*"; }
[ $# -gt 0 ] || die "usage: colab-build.sh RECIPE..."
mkdir -p "$LOGS" "$OUT"
[ -z "$DRIVE_OUT" ] || mkdir -p "$DRIVE_OUT"

chroot_run() { "$here/colab-chroot.sh" run "$@"; }
in_chroot_60() { # in_chroot_60 [RECIPE...] -- the real build script, packages only
	FLFS_PKG_ONLY=1 chroot_run /bin/bash --noprofile --norc /.bootstrap/freelfs/build/60-packages.sh "$@"
}
recipe_vr() { # recipe_vr NAME -- "version-release"
	bash -c '. "$1/recipe"; echo "$version-$release"' _ "$REPO/recipes/$1"
}
fmt() { printf '%dh%02dm%02ds' $(($1 / 3600)) $(($1 % 3600 / 60)) $(($1 % 60)); }

# flpkg itself, from the repo snapshot (a few seconds)
msg "preparing flpkg"
in_chroot_60 > "$LOGS/prepare.log" 2>&1 || { tail -20 "$LOGS/prepare.log"; die "prepare failed, see $LOGS/prepare.log"; }

save() { # save NAME -- copy the package and its log to Drive, with checksums
	[ -n "$DRIVE_OUT" ] || return 0
	local f
	for f in "$OUT/$1"-[0-9]*.flpkg; do
		cp -f "$f" "$DRIVE_OUT/"
		( cd "$DRIVE_OUT" && b=$(basename "$f") &&
			{ grep -v "  $b\$" SHA256SUMS 2> /dev/null || true; sha256sum "$b"; } > SHA256SUMS.new && mv SHA256SUMS.new SHA256SUMS )
	done
	cp -f "$LOGS/pkg-$1.log" "$DRIVE_OUT/" 2> /dev/null || true
	sync
	msg "saved $1 to $DRIVE_OUT"
}

total_start=$SECONDS
for name in "$@"; do
	[ -f "$REPO/recipes/$name/recipe" ] || die "no recipe $name"
	vr=$(recipe_vr "$name")
	have=$(ls "$OUT/$name-$vr"-*.flpkg 2> /dev/null | head -1 || true)

	if [ -z "${FORCE:-}" ] && [ -n "$have" ] && [ -e "$STAMPS/pkg-$name" ]; then
		msg "$name $vr: already built in this session, skipping"
		save "$name"
		continue
	fi
	if [ -z "${FORCE:-}" ] && [ -n "$DRIVE_OUT" ] && [ -z "$have" ]; then
		saved=$(ls "$DRIVE_OUT/$name-$vr"-*.flpkg 2> /dev/null | head -1 || true)
		if [ -n "$saved" ]; then
			msg "$name $vr: found on Drive, restoring instead of building"
			cp -f "$saved" "$OUT/"
			chroot_run /bin/bash --noprofile --norc /.bootstrap/freelfs/build/colab/chroot-restore.sh "$name"
			continue
		fi
	fi

	msg "building $name $vr with $JOBS_HEAVY/$JOBS_LIGHT jobs (heavy/light)"
	start=$SECONDS
	log=$LOGS/pkg-$name.log
	rm -f "$log"
	# progress line every minute (the step log of build/lib.sh fills while the build runs)
	( while sleep 60; do
		printf '    [%s] %s | load %s | free %s MB | %s\n' "$(fmt $((SECONDS - start)))" "$name" \
			"$(cut -d' ' -f1 /proc/loadavg)" "$(awk '/^MemAvailable:/ {print int($2 / 1024)}' /proc/meminfo)" \
			"$(tail -c 300 "$log" 2> /dev/null | tr '\r\n' '\n\n' | grep -v '^$' | tail -1 | cut -c1-110)"
	done ) &
	ticker=$!
	rc=0
	in_chroot_60 "$name" > "$LOGS/run-$name.out" 2>&1 || rc=$?
	kill "$ticker" 2> /dev/null || true
	wait "$ticker" 2> /dev/null || true
	secs=$((SECONDS - start))
	if [ "$rc" -ne 0 ]; then
		tail -40 "$LOGS/run-$name.out"
		[ -z "$DRIVE_OUT" ] || { cp -f "$log" "$DRIVE_OUT/" 2> /dev/null; cp -f "$LOGS/run-$name.out" "$DRIVE_OUT/"; }
		die "$name FAILED after $(fmt $secs) (exit $rc). Logs: $log (also copied to Drive). Earlier packages are safe."
	fi
	msg "$name $vr: built in $(fmt $secs)"
	echo "$(date -u +%FT%TZ) $name $vr $(fmt $secs) jobs=$JOBS_HEAVY/$JOBS_LIGHT" >> "$LOGS/timings.txt"
	save "$name"
	[ -z "$DRIVE_OUT" ] || cp -f "$LOGS/timings.txt" "$DRIVE_OUT/"
done
msg "all done in $(fmt $((SECONDS - total_start)))"
