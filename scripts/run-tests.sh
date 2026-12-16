#!/usr/bin/env bash
# Usage: run-tests.sh <emulator> <test-elf>...
# Contract: `<emulator> <elf>` exits 0 on pass, non-zero on fail.
set -u
emu=$1
shift
[[ $# -gt 0 ]] || { echo "no tests found (did riscv-tests build?)"; exit 1; }

pass=0
failed=()
for t in "$@"; do
    if timeout 5 "$emu" "$t" >/dev/null 2>&1; then
        pass=$((pass + 1))
    else
        rc=$?
        [[ $rc -eq 124 ]] && rc=timeout
        failed+=("$(basename "$t") ($rc)")
    fi
done

[[ ${#failed[@]} -gt 0 ]] && printf 'FAIL %s\n' "${failed[@]}"
echo "$pass/$# passed"
[[ ${#failed[@]} -eq 0 ]]
