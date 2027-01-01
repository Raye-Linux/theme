#!/bin/sh
# Builds a private menu cache from tests/fixtures with the Raye menu, in
# English and in French, and compares the result with expected-*.txt.
#   run-menu-test.sh <raye-menu-categories> <shell/menus folder>
set -eu
tool=$1
src=$2
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT INT TERM

# The package build keeps its locales in a folder named by LOCPATH; a clean
# environment for the menu tools still needs that folder to find them.
clean_env() {
    if [ -n "${LOCPATH-}" ]; then
        env -i PATH=/usr/bin:/bin LOCPATH="$LOCPATH" "$@"
    else
        env -i PATH=/usr/bin:/bin "$@"
    fi
}

mkdir -p "$work/config/menus" "$work/data/desktop-directories" "$work/data/applications"
cp "$src/raye-applications.menu" "$work/config/menus/"
cp -P "$src/applications.menu" "$work/config/menus/"
cp "$src"/desktop-directories/*.directory "$work/data/desktop-directories/"
cp "$src"/tests/fixtures/applications/*.desktop "$work/data/applications/"

status=0
for lang in en fr; do
    case $lang in
        en) locale=en_US.UTF-8 ;;
        fr) locale=fr_FR.UTF-8 ;;
    esac
    home="$work/home-$lang"
    mkdir -p "$home"
    clean_env HOME="$home" \
        XDG_CONFIG_HOME="$home/.config" XDG_DATA_HOME="$home/.local/share" \
        XDG_CACHE_HOME="$home/.cache" XDG_RUNTIME_DIR="$home" \
        XDG_CONFIG_DIRS="$work/config" XDG_DATA_DIRS="$work/data" \
        XDG_MENU_PREFIX=raye- XDG_CURRENT_DESKTOP=KDE KDESYCOCA="$work/ksycoca-$lang" \
        LANG=$locale LANGUAGE=$lang LC_ALL=$locale QT_QPA_PLATFORM=offscreen \
        "$tool" > "$work/out-$lang.txt" 2> "$work/err-$lang.txt" || {
        echo "raye-menu-categories failed ($lang):"; cat "$work/err-$lang.txt"; exit 1; }
    if ! diff -u "$src/tests/expected-$lang.txt" "$work/out-$lang.txt"; then
        echo "menu categories differ from tests/expected-$lang.txt ($lang)"
        status=1
    fi
done

# The list is one file for the whole account: a program started without the
# session's menu name (a service, a GNOME session) makes it for Start too.
for prefix in "" gnome-; do
    home="$work/home-other$prefix"
    mkdir -p "$home"
    own() {
        clean_env HOME="$home" XDG_RUNTIME_DIR="$home" \
            XDG_CONFIG_DIRS="$work/config" XDG_DATA_DIRS="$work/data" XDG_CURRENT_DESKTOP=KDE \
            LANG=en_US.UTF-8 LANGUAGE=en LC_ALL=en_US.UTF-8 QT_QPA_PLATFORM=offscreen "$@"
    }
    own ${prefix:+XDG_MENU_PREFIX=$prefix} kbuildsycoca6 --noincremental > /dev/null 2>&1
    own XDG_MENU_PREFIX=raye- "$tool" > "$work/out-other.txt" 2>&1 || :
    if ! diff -u "$src/tests/expected-en.txt" "$work/out-other.txt"; then
        echo "the list made with the menu name '$prefix' is not Raye's"
        status=1
    fi
done
exit $status
