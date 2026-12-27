# HX-Tokei

KDE Plasma 6 Wayland 窗口停留时间统计. KWin 脚本把活动窗口推到 D-Bus, 守护进程 `hx-tokeid` 写 SQLite 时间段, `hx-tokei` 出报表. 没有轮询: 窗口切换, 空闲, 锁屏, 休眠全靠事件.

```
KWin 脚本 ──Focus(sssss)──▶ org.hx.Tokei1 ─┐
Firefox 扩展 ─▶ hx_tokei_host (native messaging) ─▶ 当前站点 ─┤
ext-idle-notify-v1 / ScreenSaver / logind ─▶ 空闲 锁屏 休眠 ─┤
                                             hx-tokeid ──▶ ~/.local/share/hx-tokei/tokei.db
                                               ├─ org.hx.Island1.Provider (灵动岛今日卡片)
                                               └─ wakatime-cli 心跳 (可选)
```

## 依赖

Qt 6.5+ (Core, DBus), SQLite3, wayland-client 与 wayland-scanner (空闲检测), CMake 3.21+, Ninja.

```sh
# Arch
sudo pacman -S qt6-base sqlite wayland cmake ninja
# Debian/Ubuntu
sudo apt install qt6-base-dev libsqlite3-dev libwayland-dev wayland-protocols cmake ninja-build
```

没有 Wayland 头文件时 `-DHX_TOKEI_WAYLAND=OFF`, 空闲检测退化为只看锁屏.

## 安装

```sh
packaging/install.sh          # 默认装到 ~/.local, PREFIX=... 可改
hx-tokei doctor               # 逐项检查 KWin 脚本, 守护进程, 扩展宿主, WakaTime
```

脚本做的事 (可照着手动做):

1. `cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=~/.local -DHX_TOKEI_TESTS=OFF && cmake --build build && cmake --install build`
2. `ln -sf ~/.local/bin/hx-tokei ~/.local/bin/hx_tokei_host` (Firefox 按这个名字启动宿主)
3. KWin 脚本: `kpackagetool6 --type KWin/Script -i kwin/hx-tokei`, 在 kwinrc 启用 `hx-tokeiEnabled`, `qdbus6 org.kde.KWin /KWin reconfigure`
4. 用户服务: `packaging/hx-tokeid.service.in` 替换 `@BINDIR@` 后放到 `~/.config/systemd/user/hx-tokeid.service`, `systemctl --user enable --now hx-tokeid`
5. Firefox 宿主清单: `packaging/hx_tokei_host.json.in` 替换 `@HOST_PATH@` 后放到 `~/.mozilla/native-messaging-hosts/hx_tokei_host.json`; Firefox 把配置放在 `~/.config/mozilla` (没有 `~/.mozilla`) 时放 `~/.config/mozilla/native-messaging-hosts/`, 不能新建 `~/.mozilla` (Firefox 见到它就改用旧配置目录); 这个位置 Firefox 164 起才读, 之前的版本要 `sudo` 放到 `/usr/lib/mozilla/native-messaging-hosts/`

### Firefox 扩展

`browser/firefox` 只上报当前标签的域名, 路径和标题 (不含查询串与锚点), 用来区分网站和 B 站的视频/直播等页面类型.
正式版 Firefox 不装未签名扩展: 用 `web-ext sign --channel unlisted --source-dir browser/firefox` 签一次; 临时试用走 `about:debugging` → 此 Firefox → 临时载入 `manifest.json`.
没装扩展时按窗口标题猜站点, 精度差一些.

### 卸载

```sh
systemctl --user disable --now hx-tokeid
rm -f ~/.config/systemd/user/hx-tokeid.service ~/.mozilla/native-messaging-hosts/hx_tokei_host.json ~/.config/mozilla/native-messaging-hosts/hx_tokei_host.json
kpackagetool6 --type KWin/Script -r hx-tokei
rm ~/.local/bin/hx-tokei ~/.local/bin/hx-tokeid ~/.local/bin/hx_tokei_host
```

数据在 `~/.local/share/hx-tokei/`, 配置在 `~/.config/hx-tokei/`, 按需删除.

## 用法

```sh
hx-tokei today [--json]                 # 今日各分类合计
hx-tokei week [--json]                  # 近 7 天, 按天和分类
hx-tokei top [--json]                   # 前 10 条, 应用和网站混排, 只列超过 15 分钟的
hx-tokei top --by category|class|title|site|fg [--min 15] [--n 10]
hx-tokei sites [--json]                 # 网站榜, B 站按视频/直播等拆开
hx-tokei now                            # 当前打开的时间段
hx-tokei export --json                  # 全量明细
hx-tokei export --public                # 按 privacy.json 过滤后的公开版
hx-tokei reclassify                     # 改完规则或隐私设置后重算历史
```

日期: `--date 2026-12-26` 或 `--from D --to D`. 时区默认取 config.json 的 `timezone`.

## 配置 `~/.config/hx-tokei/`

### config.json

```json
{"timezone": "Asia/Shanghai", "idleMinutes": 5,
 "sites": {"minMinutes": 15, "top": 10},
 "wakatime": {"enabled": false, "heartbeatSeconds": 120}}
```

### rules.json

在内置 `rules/default.json` 之前生效, 先匹配者胜. 每条规则按 `class` (窗口类, 可写 `@terminals` `@browsers` 引用别名), `title`, `cmd` (终端前台进程命令行) 正则匹配, 给出 `category`. `sites` 定义站点的域名, 显示名和分类:

```json
{"rules": [{"category": "AI 协作", "class": "@terminals", "cmd": "(^|/)mytool(\\s|$)"}],
 "sites": [{"key": "bilibili.com", "name": "B 站", "category": "视频", "domains": ["bilibili.com", "b23.tv"]}]}
```

终端里跑 claude, codex, aider 等算 "AI 协作"; 改完执行 `hx-tokei reclassify`.

### privacy.json

```json
{
  "blacklist": {"mode": "private", "domains": ["bank.example.com"],
                "classes": ["^org\\.keepassxc\\.KeePassXC$"], "titles": ["病历|体检报告"]},
  "aliases": {"linux.do": {"name": "L 站"}},
  "public": {"sites": ["bilibili.com", "linux.do"], "categories": true}
}
```

- `blacklist`: 命中的应用或网站在写库前处理. `mode: "private"` 只留时间和分类, 抹掉标题, 命令行, 站点; `"drop"` 完全不记.
- `aliases`: 报表里显示的名字.
- `public`: `export --public` 只输出分类合计和这里列出的网站 (用别名), 其余一律不出.

## 灵动岛

守护进程注册 `org.hx.Island1.Provider.tokei`, 对象 `/org/hx/Island1/Provider`. `Cards()` 返回一张今日合计卡片; 只在有打开的时间段时限频发 `Changed()`.

## WakaTime

在 config.json 打开 `wakatime.enabled` 后, 每个结束的时间段按 `heartbeatSeconds` 补发心跳给 `wakatime-cli`. AI 协作记为 category `ai coding`; VS Code 系编辑器有自己的插件, 跳过. 找不到 `wakatime-cli`, 或 `~/.wakatime.cfg` 不存在/没有 api_key 且没有 `WAKATIME_API_KEY` 时, 守护进程记一条警告后不发心跳, 其余照常.

## 开发

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
build/src/daemon/hx-tokeid --simulate fixtures/demo.jsonl --db /tmp/demo.db --config fixtures/config --wakatime-dry-run
```

`--simulate` 回放事件文件, 不连 D-Bus 也不碰真实数据, `tests/simulate_e2e.sh` 用它做端到端检查.
