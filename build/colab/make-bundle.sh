#!/bin/bash
# Colab heavy-build kit, step 1 (on the laptop): pack the M2 build system plus a snapshot of this
# repo into one archive that the Colab notebook unpacks and builds in.
#
#   build/colab/make-bundle.sh [RECIPE...]
#
# Default recipes: llvm spirv-llvm-translator libclc mesa (plus spirv-headers, the notebook's small
# smoke test). Output: $COLAB_OUT/freelfs-builder-YYYYMMDD.tar.zst and a .sha256 next to it
# (default $COLAB_OUT = ~/freelfs-work/colab).
#
# The archive holds   rootfs/    the M2 system (rootfs-x86_64) WITHOUT .bootstrap/pkg/{out,out2,repo,
#                                root,build}, .bootstrap/live, logs, boot, tmp, firmware, man/doc/locale,
#                                and with sources/ reduced to the tarballs these recipes need
#                     repo/      recipes/, build/, config/, src/flpkg, sources.lock (no .git)
#                     MANIFEST.txt
# Owners are stored as root:root (the notebook unpacks as real root). The release signing key
# (~/freelfs-work/repo-key) and anything that looks like a secret key is NEVER included: the script
# refuses (and deletes the archive) if a *.key other than the build system's own bootstrap key, a
# private-key block, or the release key's contents turn up in it.
#
# Env: FLFS_WORK, COLAB_OUT, COLAB_ZSTD_LEVEL (19), COLAB_ZSTD_THREADS (2: zstd -19 needs about
# 0.7 GB per thread; raise it on a bigger host).

set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$here/../.." && pwd)
WORK=${FLFS_WORK:-$HOME/freelfs-work}
ROOTFS=${FLFS_ROOTFS:-$WORK/rootfs-x86_64}
OUTDIR=${COLAB_OUT:-$WORK/colab}
RELEASE_KEYDIR=${FLFS_RELEASE_KEYDIR:-$WORK/repo-key}
LEVEL=${COLAB_ZSTD_LEVEL:-19}
THREADS=${COLAB_ZSTD_THREADS:-2}
SMOKE=spirv-headers
DATE=$(date +%Y%m%d)
OUT=$OUTDIR/freelfs-builder-$DATE.tar.zst

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
msg() { printf '==> %s\n' "$*"; }

[ -z "${FLFS_IN_CHROOT:-}" ] || die "run this on the host, not in the chroot"
[ "$EUID" -ne 0 ] || die "run this as your normal user"
[ -x "$ROOTFS/usr/bin/bash" ] || die "no build system in $ROOTFS"
[ -e "$ROOTFS/.bootstrap/stamps/10.3-kernel" ] || die "the M2 system is not finished in $ROOTFS"
for t in tar zstd sqlite3 sha256sum flock; do command -v "$t" > /dev/null || die "need $t"; done

recipes=("$@")
[ ${#recipes[@]} -gt 0 ] || recipes=(llvm spirv-llvm-translator libclc mesa)
for r in "${recipes[@]}" "$SMOKE"; do [ -f "$TOP/recipes/$r/recipe" ] || die "no recipe $r"; done

# ---- which source files do these recipes need? ------------------------------------------------
recipe_var() { # recipe_var NAME VAR... -- print the array/scalar elements of a recipe, one per line
	bash -c '. "$1/recipe"; shift; for v; do eval "printf \"%s\n\" \"\${$v[@]}\""; done' \
		_ "$TOP/recipes/$1" "${@:2}" 2> /dev/null
}
installed=$(sqlite3 -readonly "$ROOTFS/var/lib/flpkg/db.sqlite" 'select name from packages')

need=("${recipes[@]}" "$SMOKE")
# Dependencies that have a recipe in a group the build system installs, but are not installed yet,
# must be built first: pull their sources in too (and say so).
for r in "${recipes[@]}" "$SMOKE"; do
	for d in $(recipe_var "$r" depends makedepends); do
		d=${d%%[<>=]*}
		[ -f "$TOP/recipes/$d/recipe" ] || continue
		printf '%s\n' "${need[@]}" | grep -qx "$d" && continue
		echo "$installed" | grep -qx "$d" && continue
		recipe_var "$d" groups | grep -Eqx 'desktop|live|buildtool' || continue
		echo "warning: $r needs $d, which is not installed in the build system: adding it" >&2
		need+=("$d")
	done
done
srcfiles=()
for r in "${need[@]}"; do
	mapfile -t srcs < <(recipe_var "$r" source)
	for s in "${srcs[@]}"; do
		case $s in
			*://*) name=${s%%::*}; [ "$name" != "$s" ] || name=${s##*/} ;;
			*) continue ;; # a file next to the recipe: it is in the snapshot
		esac
		[ -f "$ROOTFS/sources/$name" ] || die "source $name of $r is not in $ROOTFS/sources (run build/02-fetch.sh or build the recipe once)"
		srcfiles+=("$name")
	done
done
mapfile -t srcfiles < <(printf '%s\n' "${srcfiles[@]}" | sort -u)
msg "sources in the bundle: ${srcfiles[*]}"

# ---- pack --------------------------------------------------------------------------------------
mkdir -p "$OUTDIR"
tmpout=$OUT.part
trap 'rm -f "$tmpout"' EXIT
stage=$(mktemp -d "$OUTDIR/stage.XXXXXX")
trap 'rm -rf "$stage"; rm -f "$tmpout"' EXIT

# The repo snapshot: recipes, build scripts, config, flpkg's source. No .git, no objects, no tests' junk.
mkdir -p "$stage/repo"
tar -C "$TOP" -c --exclude='src/flpkg/*.o' --exclude='src/flpkg/flpkg' --exclude='__pycache__' \
	recipes build config src/flpkg sources.lock sources.list | tar -C "$stage/repo" -x
cat > "$stage/MANIFEST.txt" <<MAN
FreeLFS Colab builder bundle $DATE
git: $(git -C "$TOP" rev-parse --short HEAD 2> /dev/null || echo unknown)$(git -C "$TOP" diff --quiet 2> /dev/null || echo " (+ uncommitted changes)")
recipes: ${recipes[*]}
smoke test: $SMOKE
sources: ${srcfiles[*]}
MAN

# Secrets in the repo snapshot?
if grep -rIl --exclude=make-bundle.sh -e 'PRIVATE KEY' -e 'untrusted comment: minisign secret key' "$stage/repo" > "$stage/leaks" 2> /dev/null && [ -s "$stage/leaks" ]; then
	cat "$stage/leaks" >&2
	die "refusing: the repo snapshot contains a private key"
fi

excl=(
	--exclude='./.bootstrap/pkg/out/*' --exclude='./.bootstrap/pkg/out2' --exclude='./.bootstrap/pkg/repo'
	--exclude='./.bootstrap/pkg/root' --exclude='./.bootstrap/pkg/build/*' --exclude='./.bootstrap/pkg/flpkg-src'
	--exclude='./.bootstrap/live' --exclude='./.bootstrap/t' --exclude='./.bootstrap/logs/*'
	--exclude='./.bootstrap/freelfs/*'
	--exclude='./boot' --exclude='./tmp/*' --exclude='./scratch/*' --exclude='./sources/*'
	--exclude='./var/cache/flpkg/*' --exclude='./dev/*' --exclude='./proc/*' --exclude='./sys/*' --exclude='./run/*'
	--exclude='./usr/lib/firmware' --exclude='./usr/lib/go'
	--exclude='./usr/share/man' --exclude='./usr/share/doc' --exclude='./usr/share/info'
	--exclude='./usr/share/locale' --exclude='./usr/share/vim' --exclude='./usr/share/icons'
	# stamps: flpkg and its config are rebuilt from the snapshot; these packages get built again
	--exclude='./.bootstrap/stamps/p.0-*' --exclude='./.bootstrap/stamps/p.1-*' --exclude='./.bootstrap/stamps/p.9-*'
)
for r in "${need[@]}"; do excl+=(--exclude="./.bootstrap/stamps/pkg-$r"); done

msg "packing (zstd -$LEVEL -T$THREADS; this takes a while) -> $OUT"
exec 9> "$WORK/.rootfs.lock"
flock -w 900 9 || die "the build lock is busy (a build or test is running)"
{
	tar -C "$ROOTFS" -c --numeric-owner --owner=0 --group=0 --transform='s,^\.,rootfs,S' "${excl[@]}" .
	( cd "$ROOTFS/sources" && tar -c --numeric-owner --owner=0 --group=0 --transform='s,^,rootfs/sources/,r' "${srcfiles[@]}" )
	tar -C "$stage" -c --numeric-owner --owner=0 --group=0 repo MANIFEST.txt
} | nice -n 19 zstd -"$LEVEL" -T"$THREADS" --long=27 -q -o "$tmpout"
exec 9>&-

# ---- safety check: no secrets in the archive ---------------------------------------------------
msg "checking for keys in the archive"
listing=$stage/listing
zstd -dc --long=27 "$tmpout" | tar --ignore-zeros -t > "$listing"
bad=$(grep -E '\.key$|(^|/)id_(rsa|ed25519|ecdsa)$|repo-key|\.netrc$|(^|/)\.?tokens?/' "$listing" |
	grep -vx 'rootfs/.bootstrap/pkg/keys/bootstrap.key' || true)
bad+=$(grep -E '\.(pem|p12|pfx)$' "$listing" | grep -vE '^rootfs/(usr|etc)/' || true)
if [ -n "$bad" ]; then
	printf '%s\n' "$bad" >&2
	rm -f "$tmpout"
	die "refusing: key-like files in the archive (deleted it)"
fi
# By content: the small files of the archive (the repo snapshot, the build system's keys) must not
# contain a copy of any file in the release key directory.
if [ -d "$RELEASE_KEYDIR" ]; then
	mkdir -p "$stage/chk"
	zstd -dc --long=27 "$tmpout" | tar --ignore-zeros -x -C "$stage/chk" --wildcards \
		'rootfs/.bootstrap/pkg/keys/*' 'rootfs/etc/*' 'rootfs/root/*' 'repo/*' 2> /dev/null || true
	for k in "$RELEASE_KEYDIR"/*.key; do # the secret half only: the .pub half is public and ships in base-files
		[ -f "$k" ] || continue
		ksum=$(sha256sum < "$k" | cut -d' ' -f1)
		if find "$stage/chk" -type f -size "$(stat -c %s "$k")c" -exec sha256sum {} + 2> /dev/null | grep -q "^$ksum "; then
			rm -f "$tmpout"
			die "refusing: the archive contains a copy of the release key file $(basename "$k") (deleted it)"
		fi
	done
fi

mv "$tmpout" "$OUT"
trap 'rm -rf "$stage"' EXIT
( cd "$OUTDIR" && sha256sum "$(basename "$OUT")" > "$(basename "$OUT").sha256" )
size=$(du -h "$OUT" | cut -f1)
msg "bundle: $OUT"
msg "size:   $size ($(stat -c %s "$OUT") bytes)"
msg "sha256: $(cut -d' ' -f1 "$OUT.sha256")"
msg "next:   upload $OUT and $OUT.sha256 to Google Drive: MyDrive/freelfs-colab/ (see build/colab/README.md)"
