#!/usr/bin/env bash
# Installs a HX-Tokei AppImage for the current user, replacing a native install's entry points. Idempotent.
#   ~/Apps/HX-Tokei.AppImage                         the AppImage (replaced atomically)
#   ~/.local/bin/hx-tokei, hx_tokei_host             symlinks to it (AppRun picks the CLI / the Firefox host by name)
#   ~/.local/share/hx-tokei/app                      the AppImage extracted; the daemon runs from here, not through FUSE:
#                                                    stopping the unit kills the FUSE mount process with it and the
#                                                    daemon then dies of SIGBUS on its way out
#   KWin script hx-tokei                             kpackagetool6 install or upgrade, enabled in kwinrc; KWin is
#                                                    reconfigured only when the script or its kwinrc switch changed
#   ~/.config/systemd/user/hx-tokeid.service         ExecStart=<app>/AppRun daemon; daemon-reload only when the unit
#                                                    changed, enable, restart
#   <firefox>/native-messaging-hosts/hx_tokei_host.json    path = ~/.local/bin/hx_tokei_host; <firefox> is ~/.mozilla, or
#                                                    $XDG_CONFIG_HOME/mozilla when Firefox keeps its profile there
#   ~/.local/share/hx-tokei/firefox                  the extension source (sign it once, see the end of the output)
# No desktop entry: HX-Tokei has no GUI.
# Usage: packaging/install-appimage.sh [HX-Tokei-<ver>-x86_64.AppImage]   (default: newest HX-Tokei-*.AppImage in
#        the current directory, then in dist/)
# Environment: APPS_DIR (default ~/Apps), BIN_DIR (default ~/.local/bin)
set -euo pipefail

HERE="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd -- "${HERE}/.." && pwd)"
APPS_DIR="${APPS_DIR:-${HOME}/Apps}"
BIN_DIR="${BIN_DIR:-${HOME}/.local/bin}"
DEST="${APPS_DIR}/HX-Tokei.AppImage"
DATA_HOME="${XDG_DATA_HOME:-${HOME}/.local/share}"
CONFIG_HOME="${XDG_CONFIG_HOME:-${HOME}/.config}"
APP_DIR="${DATA_HOME}/hx-tokei/app"
UNIT_DEST="${CONFIG_HOME}/systemd/user/hx-tokeid.service"
KWIN_DEST="${DATA_HOME}/kwin/scripts/hx-tokei"
# a bare ~/.mozilla switches an XDG Firefox back to the legacy profile root, so never create it there
if [[ -d "${HOME}/.mozilla" || ! -d "${CONFIG_HOME}/mozilla" ]]; then
    HOST_DEST="${HOME}/.mozilla/native-messaging-hosts/hx_tokei_host.json"
else
    HOST_DEST="${CONFIG_HOME}/mozilla/native-messaging-hosts/hx_tokei_host.json"
fi
EXT_DEST="${DATA_HOME}/hx-tokei/firefox"

log() { printf '\033[1m==> %s\033[0m\n' "$*"; }
warn() { echo "warning: $*" >&2; }
die() { echo "error: $*" >&2; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }

newest() {
    local f best=""
    for f in "$@"; do [[ -f "${f}" && ( -z "${best}" || "${f}" -nt "${best}" ) ]] && best="${f}"; done
    printf '%s' "${best}"
}

src="${1:-}"
if [[ -z "${src}" ]]; then
    src="$(newest ./HX-Tokei-*.AppImage)"
    [[ -n "${src}" ]] || src="$(newest "${ROOT}"/dist/HX-Tokei-*.AppImage)"
    [[ -n "${src}" ]] || die "no HX-Tokei-*.AppImage here or in dist/; pass its path"
fi
[[ -f "${src}" ]] || die "${src}: no such file"
[[ "$(od -An -c -j8 -N3 "${src}" | tr -d ' ')" == 'AI002' ]] || die "${src} is not a type 2 AppImage"
src="$(readlink -f "${src}")"

log "AppImage -> ${DEST}"
mkdir -p "${APPS_DIR}"
if [[ "${src}" != "$(readlink -f "${DEST}" 2>/dev/null || true)" ]]; then
    install -m 0755 "${src}" "${DEST}.new"
    mv -f "${DEST}.new" "${DEST}"
fi
chmod 0755 "${DEST}"

log "extract -> ${APP_DIR}"
# next to APP_DIR so the swap below is a rename; a running daemon keeps its unlinked files
mkdir -p "${APP_DIR%/*}"
tmp="$(mktemp -d "${APP_DIR%/*}/.extract.XXXXXX")"
trap 'rm -rf "${tmp}"' EXIT
(cd "${tmp}" && "${DEST}" --appimage-extract >/dev/null 2>&1) || true
[[ -x "${tmp}/squashfs-root/AppRun" ]] || die "could not extract ${DEST}"
rm -rf "${APP_DIR}.old"
[[ ! -e "${APP_DIR}" ]] || mv "${APP_DIR}" "${APP_DIR}.old"
mv "${tmp}/squashfs-root" "${APP_DIR}"
rm -rf "${APP_DIR}.old"
share="${APP_DIR}/usr/share/hx-tokei"
[[ -f "${share}/kwin/hx-tokei/metadata.json" ]] || die "no usr/share/hx-tokei in ${DEST}"

log "CLI and Firefox host symlinks in ${BIN_DIR}"
mkdir -p "${BIN_DIR}"
for name in hx-tokei hx_tokei_host; do
    if [[ -e "${BIN_DIR}/${name}" && ! -L "${BIN_DIR}/${name}" ]]; then
        warn "replacing the native ${BIN_DIR}/${name} with a symlink to the AppImage"
    fi
    ln -sfn "${DEST}" "${BIN_DIR}/${name}"
done
if [[ -e "${BIN_DIR}/hx-tokeid" && ! -L "${BIN_DIR}/hx-tokeid" ]]; then
    warn "a native ${BIN_DIR}/hx-tokeid is still installed; the unit no longer uses it (remove it when happy)"
fi

log "KWin script hx-tokei"
if have kpackagetool6; then
    kwin_changed=""
    if ! kpackagetool6 --type KWin/Script --show hx-tokei >/dev/null 2>&1; then
        kpackagetool6 --type KWin/Script -i "${share}/kwin/hx-tokei"
        kwin_changed=1
    elif ! diff -rq "${share}/kwin/hx-tokei" "${KWIN_DEST}" >/dev/null 2>&1; then
        kpackagetool6 --type KWin/Script -u "${share}/kwin/hx-tokei"
        kwin_changed=1
    fi
    if have kwriteconfig6; then
        if [[ "$(kreadconfig6 --file kwinrc --group Plugins --key hx-tokeiEnabled 2>/dev/null)" != true ]]; then
            kwriteconfig6 --file kwinrc --group Plugins --key hx-tokeiEnabled true
            kwin_changed=1
        fi
    else
        warn "no kwriteconfig6: enable the script in System Settings > Window Management > KWin Scripts"
    fi
    if [[ -z "${kwin_changed}" ]]; then
        echo "unchanged, KWin left alone"
    elif have qdbus6; then
        qdbus6 org.kde.KWin /KWin reconfigure >/dev/null 2>&1 || warn "KWin not reachable; the script loads at next login"
    fi
else
    warn "no kpackagetool6 (not on Plasma?): KWin script not installed, the daemon gets no focus events"
fi

log "user unit -> ${UNIT_DEST}"
mkdir -p "$(dirname -- "${UNIT_DEST}")"
awk -v exec="ExecStart=${APP_DIR}/AppRun daemon" '/^ExecStart=/ { print exec; next } { print }' \
    "${share}/packaging/hx-tokeid.service.in" > "${UNIT_DEST}.new"
grep -qxF "ExecStart=${APP_DIR}/AppRun daemon" "${UNIT_DEST}.new" || die "could not set ExecStart"
unit_changed=""
if cmp -s "${UNIT_DEST}.new" "${UNIT_DEST}"; then
    rm -f "${UNIT_DEST}.new"
else
    mv -f "${UNIT_DEST}.new" "${UNIT_DEST}"
    unit_changed=1
fi

log "Firefox native host -> ${HOST_DEST}"
mkdir -p "$(dirname -- "${HOST_DEST}")"
sed "s|@HOST_PATH@|${BIN_DIR}/hx_tokei_host|" "${share}/packaging/hx_tokei_host.json.in" > "${HOST_DEST}.new"
mv -f "${HOST_DEST}.new" "${HOST_DEST}"
if [[ "${HOST_DEST}" == "${CONFIG_HOME}"/* ]]; then
    warn "Firefox reads ${HOST_DEST%/*} from version 164; before that: sudo install -Dm644 ${HOST_DEST} /usr/lib/mozilla/native-messaging-hosts/hx_tokei_host.json"
fi
mkdir -p "${EXT_DEST}"
cp -f "${share}/firefox/"* "${EXT_DEST}/"
xpi=""
if have zip && [[ -x "${EXT_DEST}/build-xpi.sh" ]]; then
    xpi="$("${EXT_DEST}/build-xpi.sh" "${DATA_HOME}/hx-tokei/hx-tokei.xpi")"
fi

if systemctl --user show-environment >/dev/null 2>&1; then
    log "systemctl --user: ${unit_changed:+daemon-reload, }enable, restart hx-tokeid"
    # enable/reenable reload the manager on their own unless told not to
    [[ -z "${unit_changed}" ]] || systemctl --user daemon-reload
    systemctl --user is-enabled -q hx-tokeid.service || systemctl --user enable --no-reload hx-tokeid.service
    systemctl --user restart hx-tokeid.service || warn "restart failed: systemctl --user status hx-tokeid"
else
    warn "no systemd user manager reachable: run 'systemctl --user daemon-reload && systemctl --user enable --now hx-tokeid' in the session"
fi

cat <<EOF
installed ${DEST}. next:
  hx-tokei doctor        (${BIN_DIR} must be on PATH)
  Firefox extension (source in ${EXT_DEST}${xpi:+, unsigned xpi ${xpi}}): release Firefox refuses unsigned add-ons.
    sign it once as an unlisted add-on: web-ext sign --channel unlisted --source-dir ${EXT_DEST}
    or for a quick try: about:debugging -> This Firefox -> Load Temporary Add-on -> ${EXT_DEST}/manifest.json
EOF
