#!/usr/bin/env bash
# Packs the extension as an unsigned .xpi (a zip with manifest.json at the root)
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=${1:-$here/hx-tokei.xpi}
rm -f "$out"
(cd "$here" && zip -q -X "$out" manifest.json background.js)
echo "$out"
