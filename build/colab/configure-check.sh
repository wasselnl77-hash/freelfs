#!/bin/bash
# INSIDE the chroot: run a recipe's prepare() and build() with ninja turned into a no-op, so only the
# CMake/Meson CONFIGURE step runs (about a minute for llvm). A typo in the recipe's options shows up
# here instead of after an hour on the G4 runtime. It does not compile anything.
#
#   colab-chroot.sh run /bin/bash /.bootstrap/freelfs/build/colab/configure-check.sh NAME
#
# Not everything configures without the earlier packages: mesa needs spirv-llvm-translator and libclc
# installed (expected failure on its "LLVMSPIRVLib" dependency until they are).

set -euo pipefail
name=${1:?usage: configure-check.sh RECIPE}
TOP=/.bootstrap/freelfs
recipe=$TOP/recipes/$name/recipe
helper=/.bootstrap/pkg/flpkg-src/recipe.sh
[ -f "$helper" ] || helper=$TOP/src/flpkg/recipe.sh
tmp=/tmp/configure-check-$name
rm -rf "$tmp"
mkdir -p "$tmp/src"
export TAR_OPTIONS=--no-same-owner

mapfile -t srcs < <(bash -c '. "$1"; printf "%s\n" "${source[@]}"' _ "$recipe")
for s in "${srcs[@]}"; do
	case $s in
		*://*) f=${s%%::*}; [ "$f" != "$s" ] || f=${s##*/} ;;
		*) cp "$TOP/recipes/$name/$s" "$tmp/src/"; continue ;;
	esac
	[ -f "/sources/$f" ] || { echo "missing /sources/$f"; exit 1; }
	case $f in
		*.tar | *.tar.* | *.tgz | *.txz | *.tbz2) tar -xf "/sources/$f" -C "$tmp/src" ;;
		*) cp "/sources/$f" "$tmp/src/" ;;
	esac
done
eval "$(bash -c '. "$1"; echo "ws=${worksrc:-}; ver=$version"' _ "$recipe")"
ws=${ws:-$name-$ver}

ninja() { echo "[configure-check] ninja $* (skipped)"; }
export -f ninja
env_common=(srcdir="$tmp/src" startdir="$TOP/recipes/$name" worksrc="$ws" pkgdir="$tmp/pkg" CARCH=x86_64
	NINJAJOBS=2 MAKEFLAGS=-j2 HOME="$tmp" SOURCE_DATE_EPOCH=1767225600)
funcs=$(bash "$helper" dump "$recipe" | tr '\0' '\n' | awk '$1 == "function" {print $2}')
for fn in prepare build; do
	echo "$funcs" | grep -qx "$fn" || { echo "[configure-check] $name has no $fn()"; continue; }
	echo "[configure-check] $name: running $fn()"
	env "${env_common[@]}" bash "$helper" run "$recipe" "$fn"
done
echo "[configure-check] $name: CONFIGURE OK"
rm -rf "$tmp"
