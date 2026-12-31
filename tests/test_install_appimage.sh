#!/usr/bin/env bash
# packaging/install-appimage.sh against releases on disk (file:// base) built from fake AppImages, with the shared
# hx-appimage-install.sh of the pinned HX-UI-Qt and a fake systemctl that runs the unit's ExecStart: fresh install,
# upgrade, a build that never confirms (rolled back), a failing self test and a tampered script (nothing changes),
# rollback by hand, the move from a pre-0.2.0 install, and tokei.db untouched throughout.
# Usage: test_install_appimage.sh <fake_appimage binary> <hx-appimage-install.sh>
set -euo pipefail
ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
FAKE="$(readlink -f "$1")"
SHARED_SRC="$(readlink -f "$2")"
d="$(mktemp -d)"; trap 'rm -rf -- "${d}"' EXIT
export HOME="${d}/home" XDG_DATA_HOME="${d}/home/.local/share" XDG_CONFIG_HOME="${d}/home/.config"
export APPS_DIR="${d}/home/Apps" BIN_DIR="${d}/home/.local/bin" HX_SYSTEMCTL="${d}/bin/systemctl"
export FAKE_REPO="${ROOT}" FAKE_LOG="${d}/daemon.log" FAKE_STATE="${d}/unit.state"
export PATH="${d}/bin:${PATH}"
mkdir -p "${HOME}" "${d}/bin"
ARCH="$(uname -m)"
A="${APPS_DIR}"
OWN="${XDG_DATA_HOME}/hx-tokei"
fails=0

ok() { echo "ok   $*"; }
bad() { echo "FAIL $*"; fails=$((fails + 1)); [[ -n "${DEBUG:-}" ]] && { ls -la "${A}" "${A}/.old" || true; cat "${d}/out"; } || true; }
check() { local what="$1"; shift; if "$@"; then ok "${what}"; else bad "${what}"; fi; }
not() { ! "$@"; }

cat > "${HX_SYSTEMCTL}" <<'EOF'
#!/bin/sh
# fake systemctl --user: restart runs ExecStart with the unit's Environment to completion; is-active says how it ended
[ "$1" = --user ] && shift
case "$1" in
    show-environment | daemon-reload | enable | is-enabled) exit 0 ;;
    restart)
        unit="${XDG_CONFIG_HOME}/systemd/user/$2"
        [ -f "${unit}" ] || exit 5
        if env $(sed -n 's/^Environment=//p' "${unit}") $(sed -n 's/^ExecStart=//p' "${unit}") >/dev/null 2>&1; then
            echo active > "${FAKE_STATE}"
        else
            echo failed > "${FAKE_STATE}"
        fi
        exit 0 ;;
    is-active)
        st="$(cat "${FAKE_STATE}" 2>/dev/null || echo inactive)"
        if [ "$2" = -q ]; then [ "${st}" = active ]; exit; fi
        echo "${st}"; [ "${st}" = active ] ;;
    *) exit 1 ;;
esac
EOF
chmod +x "${HX_SYSTEMCTL}"

# release <version> [tamper]: rel/<version>/{HX-Tokei-<version>-<arch>.AppImage, hx-appimage-install.sh, SHA256SUMS}
release() {
    local v="$1" dir="${d}/rel/$1" f
    mkdir -p "${dir}"
    f="HX-Tokei-${v}-${ARCH}.AppImage"
    cp "${FAKE}" "${dir}/${f}"
    printf 'AI\002' | dd of="${dir}/${f}" bs=1 seek=8 conv=notrunc status=none
    printf '\nbuild-%s\n' "${v}" >> "${dir}/${f}"
    cp "${SHARED_SRC}" "${dir}/hx-appimage-install.sh"
    (cd "${dir}" && sha256sum "${f}" hx-appimage-install.sh > SHA256SUMS)
    [[ "${2:-}" == tamper ]] && echo '# changed' >> "${dir}/hx-appimage-install.sh"
    return 0
}
run() { bash "${ROOT}/packaging/install-appimage.sh" "$@" >"${d}/out" 2>&1; }
inst() { local v="$1"; shift; run install --base "file://${d}/rel/${v}" --timeout 3 "$@"; }
rec() { sed -n "s/^ *\"$1\": \"\\(.*\\)\",\\{0,1\\}\$/\\1/p" "${A}/.old/HX-Tokei.swap.json"; }
linked() { [[ "$(readlink "${A}/HX-Tokei.AppImage")" == "HX-Tokei-$1-${ARCH}.AppImage" ]]; }
ran() { [[ "$(tail -n1 "${FAKE_LOG}")" == "$1 ${A}/HX-Tokei-$1-${ARCH}.AppImage" ]]; }
built() { [[ -x "${OWN}/builds/HX-Tokei-$1-${ARCH}/AppRun" ]]; }
db_same() { [[ "$(cat "${OWN}/tokei.db")" == "spans" ]]; }

for v in 0.2.0 0.3.0 0.4.0-broken 0.5.0-selftestfail; do release "${v}"; done
release 0.6.0 tamper

# a pre-0.2.0 install: plain AppImage file, one extracted copy, unit running it, a database
mkdir -p "${A}" "${OWN}/app" "${XDG_CONFIG_HOME}/systemd/user"
cp "${FAKE}" "${A}/HX-Tokei.AppImage"
printf 'AI\002' | dd of="${A}/HX-Tokei.AppImage" bs=1 seek=8 conv=notrunc status=none
echo spans > "${OWN}/tokei.db"
printf '[Service]\nExecStart=%s/app/AppRun daemon\n' "${OWN}" > "${XDG_CONFIG_HOME}/systemd/user/hx-tokeid.service"

check "install over a pre-0.2.0 install" inst 0.2.0
check "link to 0.2.0" linked 0.2.0
check "old plain file kept in .old" compgen -G "${A}/.old/HX-Tokei-legacy-*.AppImage"
check "unit runs the launcher" grep -qxF "ExecStart=${OWN}/hx-tokeid-launch" "${XDG_CONFIG_HOME}/systemd/user/hx-tokeid.service"
check "daemon ran 0.2.0 with APPIMAGE set" ran 0.2.0
check "0.2.0 confirmed" [ "$(rec state)" = confirmed ]
check "0.2.0 extracted" built 0.2.0
check "old extracted copy removed" not test -e "${OWN}/app"
check "shared script kept for rollback" test -x "${OWN}/hx-appimage-install.sh"
check "CLI symlink" [ "$(readlink "${BIN_DIR}/hx-tokei")" = "${A}/HX-Tokei.AppImage" ]
check "database untouched" db_same

check "upgrade to 0.3.0" inst 0.3.0
check "link to 0.3.0" linked 0.3.0
check "daemon ran 0.3.0" ran 0.3.0
check "0.3.0 confirmed" [ "$(rec state)" = confirmed ]
check "0.2.0 kept in .old" test -f "${A}/.old/HX-Tokei-0.2.0-${ARCH}.AppImage"
check "0.2.0 copy kept for a rollback" built 0.2.0
check "same version: nothing to do" inst 0.3.0
check "says up to date" grep -q "already up to date" "${d}/out"

check "rollback by hand" run rollback
check "link back to 0.2.0" linked 0.2.0
check "daemon restarted on 0.2.0" ran 0.2.0
check "status names the installed build" run status
check "status says 0.2.0" grep -q "installed: 0.2.0" "${d}/out"
check "database untouched" db_same
check "rolled-back 0.3.0 needs --force" not inst 0.3.0
check "--force installs it again" inst 0.3.0 --force
check "link to 0.3.0 again" linked 0.3.0
check "daemon ran 0.3.0 again" ran 0.3.0

check "a build that never confirms fails the install" not inst 0.4.0-broken
check "link back to 0.3.0" linked 0.3.0
check "0.4.0-broken rejected" grep -q '"0.4.0-broken"' "${A}/.old/HX-Tokei.swap.json"
check "record rolledBack" [ "$(rec state)" = rolledBack ]
check "daemon restarted on 0.3.0" ran 0.3.0
check "rejected version is not installed again" not inst 0.4.0-broken
check "database untouched" db_same

check "failing self test fails the install" not inst 0.5.0-selftestfail
check "says self test" grep -q "self test" "${d}/out"
check "link still 0.3.0" linked 0.3.0
check "nothing of 0.5.0 in Apps" not compgen -G "${A}/HX-Tokei-0.5.0*"

check "tampered shared script refused" not inst 0.6.0
check "says it does not match" grep -q "does not match SHA256SUMS" "${d}/out"
check "link still 0.3.0" linked 0.3.0


check "status names the installed build" run status
check "status says 0.3.0" grep -q "installed: 0.3.0" "${d}/out"
APPS_DIR="${A}" "${OWN}/hx-tokeid-launch" --prune
check "prune keeps copies of kept builds" built 0.2.0

echo "${fails} failed"
[[ "${fails}" -eq 0 ]]
