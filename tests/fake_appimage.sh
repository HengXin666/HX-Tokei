#!/bin/sh
# What a fake HX-Tokei AppImage does (see fake_appimage.cpp). The version comes from the file name; a version with
# "broken" starts a daemon that never confirms, one with "selftestfail" fails --self-test.
#   <img> --appimage-extract [pattern]   squashfs-root/ with AppRun and usr/share/hx-tokei (the repo's packaging files)
#   <img> --self-test
# The extracted AppRun, started as "AppRun daemon", appends "<version> <APPIMAGE>" to $FAKE_LOG and confirms the swap
# record the way hx-tokeid's confirmSwap does when APPIMAGE is the record's new build.
set -eu
img="$1"; shift
ver="$(basename "${img}" .AppImage)"; ver="${ver#HX-Tokei-}"; ver="${ver%-*}"
case "${1:-}" in
    --self-test)
        case "${ver}" in *selftestfail*) exit 1 ;; esac
        exit 0 ;;
    --appimage-extract)
        r=squashfs-root
        mkdir -p "${r}/usr/share/hx-tokei/packaging" "${r}/usr/share/hx-tokei/kwin/hx-tokei" "${r}/usr/share/hx-tokei/firefox"
        cp "${FAKE_REPO}/packaging/hx-tokeid-launch" "${FAKE_REPO}/packaging/hx-tokeid.service.in" \
            "${FAKE_REPO}/packaging/hx_tokei_host.json.in" "${r}/usr/share/hx-tokei/packaging/"
        echo '{}' > "${r}/usr/share/hx-tokei/kwin/hx-tokei/metadata.json"
        echo '{}' > "${r}/usr/share/hx-tokei/firefox/manifest.json"
        cat > "${r}/AppRun" <<APPRUN
#!/bin/sh
[ "\$1" = daemon ] || exit 2
echo "${ver} \${APPIMAGE}" >> "\${FAKE_LOG}"
case "${ver}" in *broken*) exit 1 ;; esac
rec="\${APPS_DIR}/.old/HX-Tokei.swap.json"
if [ -f "\${rec}" ] && grep -q "\"installed\": \"\${APPIMAGE}\"" "\${rec}"; then
    sed -i 's/"state": "pending"/"state": "confirmed"/' "\${rec}"
fi
exit 0
APPRUN
        chmod +x "${r}/AppRun" "${r}/usr/share/hx-tokei/packaging/hx-tokeid-launch"
        exit 0 ;;
esac
exit 2
