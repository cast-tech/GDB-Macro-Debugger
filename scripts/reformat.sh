#!/bin/bash

check="$1" # empty means reformat, --check means perform check

ROOT_DIR=$(dirname "$(dirname "$(readlink -f "$0")")")

BLACK="/opt/venv/bin/black"

run_black(){
    echo "$1"
    "$BLACK" "$ROOT_DIR/$1" --line-length 100 $check
    ret=$?
    echo "-----------------------------------"
    echo ""
    return $ret
}

fail=0

run_black gdb_plugin || fail=1
run_black macro_info_collector || fail=2

echo "exit code $fail"
exit $fail