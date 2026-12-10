#!/bin/bash
# Enter the unpacked FreeLFS build system as REAL root (Google Colab), the same mounts as
# build/chroot.sh but without a user namespace.
#
#   colab-chroot.sh capcheck            what does this machine allow? (mount, bind, proc, chroot ...)
#   colab-chroot.sh setup               mount dev, proc, sys, run and bind the repo and logs (idempotent)
#   colab-chroot.sh run CMD ARGS...     run CMD inside the system (does "setup" first)
#   colab-chroot.sh teardown            unmount everything again
#
# Environment:
#   BUILDER             directory with rootfs/ repo/ logs/ (default /content/freelfs)
#   FLFS_JOBS_HEAVY, FLFS_JOBS_LIGHT, FLFS_PKG_ONLY, FLFS_CHECK   handed on into the chroot
#   COLAB_MODE=mount|proot   mount (default): chroot with bind mounts. proot: no mounts, ptrace based,
#                       much slower (the fallback when mount is forbidden; needs "apt-get install proot")
#   COLAB_ROOTLESS=1    TEST MODE on a normal user's machine: runs everything inside
#                       unshare --map-root-user --mount --pid, like build/chroot.sh. Mounts vanish
#                       with the namespace, so use it with "run" only.

set -euo pipefail

BUILDER=${BUILDER:-/content/freelfs}
R=$BUILDER/rootfs
REPO=$BUILDER/repo
LOGS=$BUILDER/logs
MODE=${COLAB_MODE:-mount}
cmd=${1:-}
[ $# -eq 0 ] || shift

die() { printf 'error: %s\n' "$*" >&2; exit 1; }
msg() { printf '==> %s\n' "$*" >&2; }

if [ "${COLAB_ROOTLESS:-0}" = 1 ] && [ -z "${COLAB_NS:-}" ]; then
	[ "$EUID" -ne 0 ] || die "COLAB_ROOTLESS=1 is for a normal user"
	COLAB_NS=1 exec unshare --map-root-user --mount --pid --fork --kill-child /bin/bash "$0" "$cmd" "$@"
fi
[ "$EUID" -eq 0 ] || die "run this as root (in the notebook that is the default)"

mounted() { mountpoint -q "$1" 2> /dev/null; }

setup() {
	[ -x "$R/usr/bin/bash" ] || die "no build system in $R (unpack the bundle first)"
	mkdir -p "$R"/{dev,proc,sys,run} "$R/.bootstrap"/{freelfs,logs} "$LOGS"
	# name resolution and certificates, in case a source has to be downloaded after all
	if [ ! -s "$R/etc/resolv.conf" ] && [ -s /etc/resolv.conf ]; then cp -L /etc/resolv.conf "$R/etc/resolv.conf"; fi
	[ "$MODE" = proot ] && return 0
	if ! mounted "$R/dev"; then
		if ! mount --rbind /dev "$R/dev" 2> /dev/null; then
			msg "mount --rbind /dev failed: building a small /dev instead"
			mount -t tmpfs -o mode=0755 tmpfs "$R/dev"
			local d
			for d in null zero full random urandom tty; do
				mknod -m 666 "$R/dev/$d" c "$((16#$(stat -c %t "/dev/$d")))" "$((16#$(stat -c %T "/dev/$d")))" ||
					die "cannot create /dev/$d: no usable /dev (see the capability check, try COLAB_MODE=proot)"
			done
			mkdir -p "$R/dev/shm"
			mount -t tmpfs tmpfs "$R/dev/shm" || true
		fi
	fi
	mounted "$R/proc" || mount -t proc proc "$R/proc" 2> /dev/null || mount --bind /proc "$R/proc" ||
		die "cannot mount /proc (try COLAB_MODE=proot)"
	mounted "$R/sys" || mount --rbind /sys "$R/sys" 2> /dev/null || msg "no /sys in the chroot (not needed for these builds)"
	mounted "$R/run" || mount -t tmpfs -o mode=0755 tmpfs "$R/run"
	mounted "$R/.bootstrap/freelfs" || mount --bind "$REPO" "$R/.bootstrap/freelfs"
	mounted "$R/.bootstrap/logs" || mount --bind "$LOGS" "$R/.bootstrap/logs"
}

teardown() {
	local m
	for m in .bootstrap/logs .bootstrap/freelfs run sys proc dev; do
		if mounted "$R/$m"; then umount -R "$R/$m" 2> /dev/null || umount -l "$R/$m" || true; fi
	done
}

run() {
	setup
	[ $# -gt 0 ] || set -- /bin/bash --login
	local envv=(HOME=/root TERM="${TERM:-dumb}" PATH=/usr/bin:/usr/sbin FLFS_IN_CHROOT=1 FLFS_ARCH=x86_64
		FLFS_JOBS_HEAVY="${FLFS_JOBS_HEAVY:-}" FLFS_JOBS_LIGHT="${FLFS_JOBS_LIGHT:-}"
		FLFS_CHECK="${FLFS_CHECK:-none}" FLFS_PKG_ONLY="${FLFS_PKG_ONLY:-0}")
	# empty job counts: let build/config.sh work them out from the RAM
	local e clean=()
	for e in "${envv[@]}"; do case $e in FLFS_JOBS_*=) ;; *) clean+=("$e") ;; esac; done
	[ -z "${FLFS_JOBS_HEAVY:-}" ] || clean+=(FLFS_JOBS="$FLFS_JOBS_HEAVY")
	if [ "$MODE" = proot ]; then
		command -v proot > /dev/null || die "proot is not installed (apt-get install -y proot)"
		exec proot -0 -r "$R" -b /dev -b /proc -b /sys -b "$REPO:/.bootstrap/freelfs" -b "$LOGS:/.bootstrap/logs" \
			-w / /usr/bin/env -i "${clean[@]}" "$@"
	fi
	exec chroot "$R" /usr/bin/env -i "${clean[@]}" "$@"
}

capcheck() {
	local t ok=0 bad=0 res
	t=$(mktemp -d /tmp/capcheck.XXXXXX)
	mkdir "$t/a" "$t/b" "$t/c" "$t/d" "$t/e"
	row() { printf '  %-34s %s\n' "$1" "$2"; }
	try() { # try LABEL CMD... -- run CMD quietly, print OK/FAILED
		local label=$1
		shift
		if "$@" > /dev/null 2>&1; then row "$label" OK; ok=$((ok + 1)); else row "$label" "FAILED"; bad=$((bad + 1)); fi
	}
	tryopt() { # like try, but a failure is only informational
		local label=$1
		shift
		if "$@" > /dev/null 2>&1; then row "$label" OK; else row "$label" "failed (optional)"; fi
	}
	# Every test mounts on its own directory and unmounts lazily (-l: also works for nested mounts).
	# Nothing here ever uses rm -r: a leftover mount must not be walked into.
	mnt_umount() { # mnt_umount DIR CMD... -- run the mount command, then detach DIR again
		local d=$1
		shift
		"$@" && umount -l "$d"
	}
	echo "Capability check (user $(id -un), kernel $(uname -r))"
	try "running as root" test "$EUID" -eq 0
	try "mount tmpfs" mnt_umount "$t/a" mount -t tmpfs tmpfs "$t/a"
	try "bind mount" mnt_umount "$t/b" mount --bind "$t" "$t/b"
	try "mount --rbind /dev" mnt_umount "$t/c" mount --rbind /dev "$t/c"
	try "mount -t proc" mnt_umount "$t/d" mount -t proc proc "$t/d"
	tryopt "mount --rbind /sys (optional)" mnt_umount "$t/e" mount --rbind /sys "$t/e"
	try "mknod char device" mknod -m 666 "$t/n" c 1 3
	tryopt "unshare --mount (informational)" unshare --mount true
	if [ -x "$R/usr/bin/true" ]; then
		try "chroot into the build system" chroot "$R" /usr/bin/true
		if [ "$bad" -eq 0 ]; then
			res=$(chroot "$R" /usr/bin/bash -c 'echo ran; nproc' 2> /dev/null | tr '\n' ' ') || true
			row "bash inside the chroot" "${res:-FAILED}"
		fi
	else
		row "chroot into the build system" "SKIPPED (not unpacked yet)"
	fi
	rm -f "$t/n"
	for d in a b c d e; do mountpoint -q "$t/$d" && echo "warning: $t/$d is still mounted, left alone" >&2; rmdir "$t/$d" 2> /dev/null || true; done
	rmdir "$t" 2> /dev/null || true
	echo
	echo "Machine: $(nproc) CPUs, $(awk '/^MemTotal:/ {printf "%d", $2/1048576}' /proc/meminfo) GB RAM, $(df -BG --output=avail /content 2> /dev/null | tail -1 | tr -d ' ') free on /content"
	echo
	if [ "$bad" -eq 0 ]; then
		echo "RESULT: GOOD. mount + chroot work; the build uses COLAB_MODE=mount (the default)."
	else
		echo "RESULT: $bad check(s) FAILED. What to do:"
		echo "  - 'mount --rbind /dev' failed only: colab-chroot.sh builds a small /dev by itself, nothing to do."
		echo "  - 'mount -t proc' failed only: it falls back to a bind mount of /proc, nothing to do."
		echo "  - 'mount tmpfs'/'bind mount'/'chroot' failed: this runtime forbids what the build needs."
		echo "    Fallback: COLAB_MODE=proot (apt-get install -y proot). No mounts needed, but proot traces every"
		echo "    system call with ptrace: expect a build 2 to 5 times slower, which costs real G4 minutes; if"
		echo "    ptrace is blocked too it does not work at all (that path is untested). Do NOT start the G4 run"
		echo "    this way without timing the smoke test on the CPU runtime first and comparing it with the laptop."
	fi
	[ "$bad" -eq 0 ]
}

case $cmd in
	capcheck) capcheck ;;
	setup) setup ;;
	teardown) teardown ;;
	run) run "$@" ;;
	*) die "usage: colab-chroot.sh capcheck|setup|run CMD...|teardown" ;;
esac
