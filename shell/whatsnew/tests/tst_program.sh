#!/bin/sh
# The program when it has nothing to do, without a screen (it must decide
# before it needs one), and the names its units look for.
#   tst_program.sh PROGRAM UNIT-FOLDER VERSION
set -eu
program=$1; units=$2; version=$3
home=$(mktemp -d); trap 'rm -r -- "$home"' EXIT
export XDG_CONFIG_HOME="$home" QT_QPA_PLATFORM=none-on-purpose
fail() { echo "$*"; exit 1; }
run() { timeout 20 "$program" --after-sign-in; }

run || fail "a new account: it tried to show something"
[ -e "$home/raye/whats-new/$version" ] || fail "a new account: not marked as shown"
run || fail "already shown: it tried to show something"

mkdir -p "$home/raye/whats-new"; rm -- "$home/raye/whats-new/$version"
: > "$home/raye/welcome-done"; touch -d 2020-01-01 "$home/raye/welcome-done"
: > "$home/raye/whats-new/never"
run || fail "never: it tried to show something"
[ ! -e "$home/raye/whats-new/$version" ] || fail "never: marked as shown"

for unit in raye-whatsnew.timer raye-whatsnew.service; do
    grep -qxF "ConditionPathExists=!%E/raye/whats-new/$version" "$units/$unit" || fail "$unit: no condition on the version"
    grep -qxF "ConditionPathExists=!%E/raye/whats-new/never" "$units/$unit" || fail "$unit: no condition on never"
done
