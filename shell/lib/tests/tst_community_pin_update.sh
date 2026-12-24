#!/bin/sh
# raye-taskbar-community-pin.sh: inserts raye-community.desktop right after
# org.raye.settings.desktop for existing users with a custom [Taskbar] Pinned,
# appends when Settings is absent, leaves accounts without a Pinned override
# alone so they inherit /etc/xdg/rayeshellrc, and never duplicates it.
#   tst_community_pin_update.sh <path to raye-taskbar-community-pin.sh>
set -eu
script=$1
command -v kreadconfig6 >/dev/null && command -v kwriteconfig6 >/dev/null || exit 77
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
export XDG_CONFIG_HOME="$dir"
file="$dir/rayeshellrc"
fail() { echo "FAIL: $1"; [ -f "$file" ] && cat "$file"; exit 1; }
# the message for the running shell, sent once the value is written
mkdir "$dir/bin"
cat > "$dir/bin/busctl" <<'X'
#!/bin/sh
grep -q raye-community "$XDG_CONFIG_HOME/rayeshellrc" && echo "$*" >> "$XDG_CONFIG_HOME/bus.log"
X
chmod +x "$dir/bin/busctl"
PATH="$dir/bin:$PATH"
read_pinned() { kreadconfig6 --file "$file" --group Taskbar --key Pinned --default __unset__; }

# 1. No user rayeshellrc: do not create one (inherits /etc/xdg/rayeshellrc)
sh "$script"
[ ! -e "$file" ] || fail "created rayeshellrc when none existed"

# 2. User rayeshellrc without [Taskbar] Pinned: leave untouched
printf '[Appearance]\nLook=windows10\n' > "$file"
sh "$script"
[ "$(read_pinned)" = "__unset__" ] || fail "added Pinned when user had no override"

# 3. Existing default pins: Raye Community goes right after Settings
printf '[Taskbar]\nPinned=org.kde.dolphin.desktop,firefox.desktop,org.raye.store.desktop,org.raye.settings.desktop\n' > "$file"
sh "$script"
want="org.kde.dolphin.desktop,firefox.desktop,org.raye.store.desktop,org.raye.settings.desktop,raye-community.desktop"
[ "$(read_pinned)" = "$want" ] || fail "expected $want, got $(read_pinned)"

grep -qx -- "--user emit /rayeshellrc org.kde.kconfig.notify ConfigChanged a{saay} 1 Taskbar 1 6 80 105 110 110 101 100" "$dir/bus.log" \
    || fail "the running shell was not told"

# 4. Customized pins with extra apps after Settings: insert right after Settings
printf '[Taskbar]\nPinned=org.kde.dolphin.desktop,org.raye.settings.desktop,steam.desktop\n' > "$file"
sh "$script"
want="org.kde.dolphin.desktop,org.raye.settings.desktop,raye-community.desktop,steam.desktop"
[ "$(read_pinned)" = "$want" ] || fail "expected $want, got $(read_pinned)"

# 5. Idempotent: running again does not duplicate or move Raye Community
sh "$script"
[ "$(read_pinned)" = "$want" ] || fail "second run changed pins to $(read_pinned)"

# 6. User already pinned Raye Community elsewhere: keep their position
printf '[Taskbar]\nPinned=raye-community.desktop,org.kde.dolphin.desktop,org.raye.settings.desktop\n' > "$file"
sh "$script"
want="raye-community.desktop,org.kde.dolphin.desktop,org.raye.settings.desktop"
[ "$(read_pinned)" = "$want" ] || fail "moved existing raye-community pin to $(read_pinned)"

# 7. Settings not pinned: append Raye Community at the end
printf '[Taskbar]\nPinned=org.kde.dolphin.desktop,firefox.desktop\n' > "$file"
sh "$script"
want="org.kde.dolphin.desktop,firefox.desktop,raye-community.desktop"
[ "$(read_pinned)" = "$want" ] || fail "expected $want, got $(read_pinned)"

# 8. Explicitly empty Pinned=: add Raye Community once
printf '[Taskbar]\nPinned=\n' > "$file"
sh "$script"
[ "$(read_pinned)" = "raye-community.desktop" ] || fail "expected raye-community.desktop, got $(read_pinned)"

echo PASS
