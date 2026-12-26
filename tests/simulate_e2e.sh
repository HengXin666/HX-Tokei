#!/usr/bin/env bash
# Replays fixtures/demo.jsonl through hx-tokeid and checks the CLI reports
set -euo pipefail
daemon=$1 cli=$2 fixtures=$3 work=$4
rm -rf "$work" && mkdir -p "$work"
db=$work/demo.db
"$daemon" --simulate "$fixtures/demo.jsonl" --db "$db" --config "$fixtures/config" --wakatime-dry-run >"$work/simulate.txt"
grep -q "0 errors" "$work/simulate.txt"
grep -q -- "--category ai coding" "$work/simulate.txt"
! grep -q -- "--entity code " "$work/simulate.txt"

run() { "$cli" "$@" --db "$db" --config "$fixtures/config"; }
run today --date 2026-12-26 --json >"$work/today.json"
python3 - "$work/today.json" <<'EOF'
import json, sys
d = json.load(open(sys.argv[1]))
cats = {c["name"]: c["minutes"] for c in d["categories"]}
assert cats["AI 协作"] == 185, cats
assert cats["论坛"] == 55, cats
assert d["totalMs"] == 29695000, d["totalMs"]
EOF
run today --date 2026-12-25 --json | python3 -c 'import json,sys; d=json.load(sys.stdin); assert d["totalMs"]==40*60000, d'
run sites --date 2026-12-26 --json | python3 -c '
import json,sys
d=json.load(sys.stdin)
assert d["bilibili"]["minutes"]==45, d
assert [s["name"] for s in d["sites"]][:2]==["B 站","Claude"], d
kinds={k["key"]:k["minutes"] for k in d["bilibili"]["kinds"]}
assert kinds=={"live":25,"video":20}, kinds'
run export --public --date 2026-12-26 | python3 -c '
import json,sys
raw=sys.stdin.read(); d=json.loads(raw)
assert "V2EX" not in raw and "firefox" not in raw and "konsole" not in raw, raw
assert {s["name"] for s in d["sites"]}=={"B 站","L 站"}, d'
run top --json --date 2026-12-26 | python3 -c '
import json,sys
d=json.load(sys.stdin)
assert d["by"]=="entry" and 0<len(d["items"])<=10, d
assert all(i["minutes"]>=15 for i in d["items"]), d
keys=[i.get("key","") for i in d["items"]]
assert "site:bilibili.com" in keys and any(k.startswith("app:") for k in keys), keys'
run top --by fg --date 2026-12-26 >"$work/top.txt"
grep -q codex "$work/top.txt"
run reclassify >"$work/reclassify.txt"
grep -q "15 spans, 0 changed" "$work/reclassify.txt"
echo "simulate e2e ok"
