#!/bin/sh
# raye-taskbar-switch writes the pins and the alignment, and tells the
# running shell about each of them, whatever becomes of kwriteconfig6's own
# message.
#   tst_switch_tells_shell.sh <path to raye-taskbar-switch>
set -eu
script=$1
command -v kwriteconfig6 >/dev/null || exit 77
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
mkdir "$dir/bin" "$dir/config"
export XDG_CONFIG_HOME="$dir/config" XDG_STATE_HOME="$dir/state" LOG="$dir/bus.log"
cat > "$dir/bin/busctl" <<'X'
#!/bin/sh
case "$*" in
*' emit '*) echo "$*" >> "$LOG" ;;
*'MODE = "read"'*) echo 's "raye-taskbar-pins: a.desktop,b.desktop\nraye-taskbar-alignment: left\n"' ;;
*'MODE = "apply"'*) echo 's "switched"' ;;
esac
X
chmod +x "$dir/bin/busctl"
echo > "$dir/switch.js"
PATH="$dir/bin:$PATH" RAYE_TASKBAR_SWITCH_SCRIPT="$dir/switch.js" RAYE_TASKBAR_SYNC=/nonexistent sh "$script"
head="--user emit /rayeshellrc org.kde.kconfig.notify ConfigChanged a{saay} 1 Taskbar 1"
for want in "$head 6 80 105 110 110 101 100" "$head 9 65 108 105 103 110 109 101 110 116"; do
    grep -qxF -- "$want" "$LOG" || { echo "FAIL: not sent: $want"; cat "$LOG" 2>/dev/null; exit 1; }
done
grep -qx 'Pinned=a.desktop,b.desktop' "$dir/config/rayeshellrc" || { echo "FAIL: pins not written"; exit 1; }
grep -qx 'Alignment=left' "$dir/config/rayeshellrc" || { echo "FAIL: alignment not written"; exit 1; }
echo PASS
