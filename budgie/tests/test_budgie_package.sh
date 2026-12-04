#!/bin/sh
# The raye-budgie package as it ships: the sign-in entry, the panel
# layout and the wallpaper override. Run from the build (ctest), with
# the repository root as the first argument.
set -u
root=$1
failed=0
check() { # description, then a command that must succeed
    what=$1; shift
    if "$@"; then echo "ok $what"; else echo "FAILED $what"; failed=1; fi
}

check "the session entry names Budgie" grep -q '^DesktopNames=Budgie$' "$root/budgie/session/raye-budgie.desktop"
check "the session entry runs our wrapper" grep -q '^Exec=/usr/bin/raye-budgie-session$' "$root/budgie/session/raye-budgie.desktop"
check "the session wrapper is executable" test -x "$root/budgie/session/raye-budgie-session"
check "the session wrapper starts the distro session" grep -q 'exec startbudgielabwc' "$root/budgie/session/raye-budgie-session"

# every applet of the panel has its own section with a plugin id
check "the panel has a Panels section" grep -q '^\[Panels\]$' "$root/budgie/panel.ini"
check "the panel lists one panel" sh -c "grep -q '^Panels=Top Panel$' '$root/budgie/panel.ini'"
children=$(sed -n '/^\[Top Panel\]$/,/^\[/p' "$root/budgie/panel.ini" | sed -n 's/^Children=//p')
check "the panel has applets" [ -n "$children" ]
IFS=';'
set -- $children
unset IFS
for child in "$@"; do
    [ -n "$child" ] || continue
    check "the panel's $child has a section" sh -c "grep -q '^\[$child\]$' '$root/budgie/panel.ini'"
    check "the panel's $child names a plugin" sh -c "sed -n '/^\[$child\]$/,/^\[/p' '$root/budgie/panel.ini' | grep -q '^ID=.'"
done

# the wallpaper override points at the Raye wallpaper that ships
check "the override sets the Raye wallpaper" sh -c "grep -q \"picture-uri = 'file:///usr/share/wallpapers/Raye/contents/images/3840x2160.png'\" '$root/budgie/schemas/90_raye-budgie.gschema.override'"
check "that wallpaper exists" test -f "$root/wallpaper/Raye/contents/images/3840x2160.png"

exit $failed
