#!/usr/bin/env bash
# Builds and installs hx-tokei into ~/.local, the KWin script, the user service and the Firefox native host
set -euo pipefail
repo=$(cd "$(dirname "$0")/.." && pwd)
prefix=${PREFIX:-$HOME/.local}
build=${BUILD_DIR:-$repo/build}
bindir=$prefix/bin

cmake -S "$repo" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" -DHX_TOKEI_TESTS=OFF
cmake --build "$build"
cmake --install "$build"
ln -sf "$bindir/hx-tokei" "$bindir/hx_tokei_host" # Firefox starts the host by this name

# KWin script: install or upgrade, enable; reconfigure KWin only when one of them changed something
kwin_changed=
if ! kpackagetool6 --type KWin/Script --show hx-tokei >/dev/null 2>&1; then
    kpackagetool6 --type KWin/Script -i "$repo/kwin/hx-tokei"
    kwin_changed=1
elif ! diff -rq "$repo/kwin/hx-tokei" "${XDG_DATA_HOME:-$HOME/.local/share}/kwin/scripts/hx-tokei" >/dev/null 2>&1; then
    kpackagetool6 --type KWin/Script -u "$repo/kwin/hx-tokei"
    kwin_changed=1
fi
if [[ $(kreadconfig6 --file kwinrc --group Plugins --key hx-tokeiEnabled 2>/dev/null) != true ]]; then
    kwriteconfig6 --file kwinrc --group Plugins --key hx-tokeiEnabled true
    kwin_changed=1
fi
[[ -z $kwin_changed ]] || qdbus6 org.kde.KWin /KWin reconfigure

# user service; daemon-reload only when the unit changed (enable reloads on its own without --no-reload)
unit=${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user/hx-tokeid.service
mkdir -p "${unit%/*}"
sed "s|@BINDIR@|$bindir|" "$repo/packaging/hx-tokeid.service.in" >"$unit.new"
if cmp -s "$unit.new" "$unit"; then
    rm -f "$unit.new"
else
    mv -f "$unit.new" "$unit"
    systemctl --user daemon-reload
fi
systemctl --user is-enabled -q hx-tokeid.service || systemctl --user enable --no-reload hx-tokeid.service
systemctl --user restart hx-tokeid.service

# Firefox native messaging host + unsigned xpi
# a bare ~/.mozilla switches an XDG Firefox back to the legacy profile root, so never create it there
conf=${XDG_CONFIG_HOME:-$HOME/.config}
host_dir=$HOME/.mozilla/native-messaging-hosts
if [[ ! -d $HOME/.mozilla && -d $conf/mozilla ]]; then
    host_dir=$conf/mozilla/native-messaging-hosts
    echo "Firefox reads $host_dir from version 164; before that: sudo install -Dm644 $host_dir/hx_tokei_host.json /usr/lib/mozilla/native-messaging-hosts/hx_tokei_host.json" >&2
fi
mkdir -p "$host_dir"
sed "s|@HOST_PATH@|$bindir/hx_tokei_host|" "$repo/packaging/hx_tokei_host.json.in" >"$host_dir/hx_tokei_host.json"
xpi=$("$repo/browser/firefox/build-xpi.sh" "$build/hx-tokei.xpi")

cat <<EOF
installed. next:
  hx-tokei doctor
  Firefox extension: $xpi is unsigned; release Firefox refuses unsigned add-ons permanently.
    sign it once as an unlisted add-on: web-ext sign --channel unlisted --source-dir $repo/browser/firefox
    or for a quick try: about:debugging -> This Firefox -> Load Temporary Add-on -> $repo/browser/firefox/manifest.json
  WakaTime: set "wakatime": {"enabled": true} in ~/.config/hx-tokei/config.json after doctor shows an api key
EOF
