#!/usr/bin/env bash
# Usage: run-tests.sh <emulator> <test-elf>...
# Contract: `<emulator> <elf> <tohost-hex>` exits 0 on pass, non-zero on fail.
# tohost moves between tests (0x80001000, 0x80002000, ...), so read it from each ELF.
set -u
nm=${NM:-riscv64-elf-nm}
emu=$1
shift
[[ $# -gt 0 ]] || { echo "no tests found (did riscv-tests build?)"; exit 1; }

pass=0
failed=()
for t in "$@"; do
    tohost=$("$nm" "$t" | awk '$3 == "tohost" { print $1 }')
    if [[ -z $tohost ]]; then
        failed+=("$(basename "$t") (no tohost symbol)")
        continue
    fi
    if timeout 5 "$emu" "$t" "$tohost" >/dev/null 2>&1; then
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
