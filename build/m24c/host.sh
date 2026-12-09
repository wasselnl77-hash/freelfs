#!/bin/bash
# m24c, host side (no root, no network, no QEMU): the flpkg "installed - run it with" message, flsh's PATH, and the
# fledit save fallback logic is covered in QEMU (fledit-stick.cmds). Every check can fail.
here=$(cd "$(dirname "$0")/../.." && pwd)
S=$here/src/flpkg/sources.sh
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
fail=0
check() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; fail=1; fi; }

# ---- flpkg: the message after an install --------------------------------------------------------------
mkdir -p "$d/bin" "$d/state" "$d/home/.nix-profile/bin" "$d/home/.local/bin"
cat > "$d/bin/nix" <<'F'
#!/bin/sh
case "$*" in *"profile install"*) : > "$HOME/.nix-profile/bin/hello"; chmod 755 "$HOME/.nix-profile/bin/hello" ;; esac
exit 0
F
cat > "$d/bin/native" <<'F'
#!/bin/sh
exit 0
F
chmod 755 "$d/bin/nix" "$d/bin/native"
run() { env HOME="$d/home" PATH="$PATH" FLPKG_NIX="$d/bin/nix" FLPKG_NATIVE="$d/bin/native" FLPKG_NIX_NO_SERVICE_CHECK=1 \
	FLPKG_STATE="$d/state" FLPKG_LIVE_DIR="$d/nolive" FLPKG_ASSUME_TTY= bash "$S" "$@" < /dev/null 2>&1; }
out=$(run install --from=nix --yes hello)
check "nix: says 'installed — run it with: hello'" 'printf "%s" "$out" | grep -q "installed — run it with: hello"'
check "nix: a terminal without ~/.nix-profile/bin in PATH is told to open a new one" 'printf "%s" "$out" | grep -q "open a new terminal"'
out=$(env PATH="$PATH:$d/home/.nix-profile/bin" HOME="$d/home" FLPKG_NIX="$d/bin/nix" FLPKG_NATIVE="$d/bin/native" FLPKG_NIX_NO_SERVICE_CHECK=1 \
	FLPKG_STATE="$d/state" FLPKG_LIVE_DIR="$d/nolive" bash "$S" install --from=nix --yes hello < /dev/null 2>&1)
check "nix: a terminal that has it needs no new window" '! printf "%s" "$out" | grep -q "open a new terminal"'

# ---- flsh: ~/.local/bin and ~/.nix-profile/bin are on the PATH of every shell, a program that appears later is found ----
B=$d/flsh
if gcc -O1 -std=gnu17 -D_GNU_SOURCE -o "$B" "$here"/src/flsh/*.c -lm 2> /dev/null; then
	mkdir -p "$d/h/.local/bin" "$d/h/.nix-profile/bin"
	printf '#!/bin/sh\necho ran-local\n' > "$d/h/.local/bin/htop-test"; chmod 755 "$d/h/.local/bin/htop-test"
	out=$(env -i HOME="$d/h" PATH=/usr/bin:/bin "$B" -c 'echo $PATH; htop-test')
	check "flsh: ~/.local/bin and ~/.nix-profile/bin are in PATH from the start" 'printf "%s" "$out" | head -1 | grep -q "$d/h/.local/bin:$d/h/.nix-profile/bin"'
	check "flsh: a command in ~/.local/bin runs" 'printf "%s" "$out" | grep -q ran-local'
	# same shell: first a miss, then the program appears, then it is found (no negative cache, no stale hash)
	printf '#!/bin/sh\necho ran-nix\n' > "$d/hello-new"; chmod 755 "$d/hello-new"
	out=$(env -i HOME="$d/h" PATH=/usr/bin:/bin "$B" -c "hello-new 2>/dev/null; echo miss=\$?; cp $d/hello-new $d/h/.nix-profile/bin/hello-new; hello-new; echo hit=\$?")
	check "flsh: a miss is not remembered: installed later, found in the same shell" 'printf "%s" "$out" | grep -q "miss=127" && printf "%s" "$out" | grep -q "hit=0"'
	out=$(env -i HOME="$d/h" PATH="$d/h/.local/bin:/usr/bin:/bin" "$B" -c 'echo $PATH')
	check "flsh: nothing is added twice" '[ "$(printf "%s" "$out" | grep -o "$d/h/.local/bin" | wc -l)" = 1 ]'
else
	check "flsh builds on the host" false
fi

# ---- /etc/profile ---------------------------------------------------------------------------------------
out=$(env -i HOME="$d/h" sh -c '. '"$here"'/config/etc/profile; echo $PATH' 2> /dev/null | tail -1)
check "/etc/profile puts both directories on the PATH" 'printf "%s" "$out" | grep -q "$d/h/.local/bin:$d/h/.nix-profile/bin"'

[ "$fail" = 0 ] && echo "m24c host: PASS" || { echo "m24c host: FAIL"; exit 1; }
