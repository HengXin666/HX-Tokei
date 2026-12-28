<p align="center">
  <img src="docs/assets/hero.svg" width="100%" alt="HX-Tokei: KDE Plasma 6 Wayland 窗口停留时间统计, 看板娘把各个窗口的时间缠到表盘上">
</p>

<p align="center">
  <a href="https://github.com/HengXin666/HX-Tokei/actions/workflows/appimage.yml"><img alt="appimage" src="https://img.shields.io/github/actions/workflow/status/HengXin666/HX-Tokei/appimage.yml?branch=main&style=flat-square&label=AppImage&color=f5b942"></a>
  <img alt="KDE Plasma 6 Wayland" src="https://img.shields.io/badge/KDE%20Plasma-6%20Wayland-1d99f3?style=flat-square&logo=kde&logoColor=white">
  <img alt="C++20 / Qt 6.5+" src="https://img.shields.io/badge/C%2B%2B20-Qt%206.5%2B-41cd52?style=flat-square&logo=qt&logoColor=white">
  <img alt="SQLite" src="https://img.shields.io/badge/SQLite-%E5%8D%95%E6%96%87%E4%BB%B6-58c4ff?style=flat-square&logo=sqlite&logoColor=white">
  <img alt="零轮询" src="https://img.shields.io/badge/%E8%BD%AE%E8%AF%A2-0%20%E6%AC%A1-ff88ff?style=flat-square">
  <a href="LICENSE"><img alt="license MIT" src="https://img.shields.io/badge/license-MIT-f5b942?style=flat-square"></a>
</p>

<p align="center"><b>你的一天花在哪, 不用开着秒表也知道.</b><br>KWin 推窗口焦点 · 守护进程写 SQLite 时间段 · 命令行出报表 · 窗口切换, 空闲, 锁屏, 休眠全靠事件</p>

<p align="center"><img src="docs/assets/terminal.svg" width="100%" alt="hx-tokei today 与 hx-tokei sites 的真实输出: 按分类与网站列出时长, 回放 fixtures/demo.jsonl 得到"></p>

---

## 它是怎么工作的

<p align="center"><img src="docs/assets/flow.svg" width="100%" alt="数据流: KWin 脚本, Firefox 扩展, 空闲锁屏休眠三路事件进 hx-tokeid, 写 SQLite, 再给灵动岛和 WakaTime"></p>

1. **窗口焦点**: Wayland 下应用看不到别的窗口, 只有 KWin 知道. KWin 脚本在活动窗口或标题变化时经 D-Bus 调 `org.hx.Tokei1` 的 `Focus(sssss)`.
2. **当前网站**: Firefox 扩展经 native messaging 把当前标签的域名, 路径和标题交给 `hx_tokei_host`; 没装扩展时按窗口标题猜站点.
3. **空闲与会话**: `ext-idle-notify-v1`, ScreenSaver 和 logind 告诉守护进程什么时候空闲, 锁屏, 休眠, 这些时间不计.
4. **记录与分类**: `hx-tokeid` 把每一段停留写成 SQLite 时间段, 按规则归类 (终端里跑 claude, codex, aider 算 "AI 协作"), 隐私黑名单在写库前生效.
5. **出口**: `hx-tokei` 出报表; 灵动岛上一张今日卡片; 可选给 `wakatime-cli` 补发心跳.

<details>
<summary>纯文本版</summary>

```
KWin 脚本 ──Focus(sssss)──▶ org.hx.Tokei1 ─┐
Firefox 扩展 ─▶ hx_tokei_host (native messaging) ─▶ 当前站点 ─┤
ext-idle-notify-v1 / ScreenSaver / logind ─▶ 空闲 锁屏 休眠 ─┤
                                             hx-tokeid ──▶ ~/.local/share/hx-tokei/tokei.db
                                               ├─ org.hx.Island1.Provider (灵动岛今日卡片)
                                               └─ wakatime-cli 心跳 (可选)
```

</details>

## 特性

<p align="center"><img src="docs/assets/features.svg" width="100%" alt="六个特性: 事件驱动零轮询, 自动分类, 网站与视频, 隐私先行, 报表命令行, 灵动岛与 WakaTime"></p>

<p align="center"><img src="docs/assets/metrics.svg" width="100%" alt="几个数: 0 次轮询, 9 组单元测试加回放端到端, 上榜门槛 15 分钟, 数据全在本机一个 SQLite 文件"></p>

## 快速开始

### AppImage (推荐)

CI 的 `appimage` 工作流每次合入都会产出 `HX-Tokei-<版本>-x86_64.AppImage` (Actions 页面的产物; 打 `v*` 标签时还会发 Release).

```sh
packaging/install-appimage.sh HX-Tokei-0.1.0-x86_64.AppImage   # 装到 ~/Apps, 链接 hx-tokei, 装 KWin 脚本和用户服务
hx-tokei doctor                                               # 逐项检查 KWin 脚本, 守护进程, 扩展宿主, WakaTime
```

### 从源码

依赖: Qt 6.5+ (Core, DBus), SQLite3, wayland-client 与 wayland-scanner (空闲检测), CMake 3.21+, Ninja.

```sh
# Arch
sudo pacman -S qt6-base sqlite wayland cmake ninja
# Debian/Ubuntu
sudo apt install qt6-base-dev libsqlite3-dev libwayland-dev wayland-protocols cmake ninja-build

packaging/install.sh          # 默认装到 ~/.local, PREFIX=... 可改
hx-tokei doctor
```

没有 Wayland 头文件时 `-DHX_TOKEI_WAYLAND=OFF`, 空闲检测退化为只看锁屏.

<details>
<summary><code>install.sh</code> 做的事 (可照着手动做)</summary>

1. `cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=~/.local -DHX_TOKEI_TESTS=OFF && cmake --build build && cmake --install build`
2. `ln -sf ~/.local/bin/hx-tokei ~/.local/bin/hx_tokei_host` (Firefox 按这个名字启动宿主)
3. KWin 脚本: `kpackagetool6 --type KWin/Script -i kwin/hx-tokei`, 在 kwinrc 启用 `hx-tokeiEnabled`, `qdbus6 org.kde.KWin /KWin reconfigure`
4. 用户服务: `packaging/hx-tokeid.service.in` 替换 `@BINDIR@` 后放到 `~/.config/systemd/user/hx-tokeid.service`, `systemctl --user enable --now hx-tokeid`
5. Firefox 宿主清单: `packaging/hx_tokei_host.json.in` 替换 `@HOST_PATH@` 后放到 `~/.mozilla/native-messaging-hosts/hx_tokei_host.json`; Firefox 把配置放在 `~/.config/mozilla` (没有 `~/.mozilla`) 时放 `~/.config/mozilla/native-messaging-hosts/`, 不能新建 `~/.mozilla` (Firefox 见到它就改用旧配置目录); 这个位置 Firefox 164 起才读, 之前的版本要 `sudo` 放到 `/usr/lib/mozilla/native-messaging-hosts/`

</details>

### Firefox 扩展

`browser/firefox` 只上报当前标签的域名, 路径和标题 (不含查询串与锚点), 用来区分网站和 B 站的视频/直播等页面类型.
正式版 Firefox 不装未签名扩展: 用 `web-ext sign --channel unlisted --source-dir browser/firefox` 签一次; 临时试用走 `about:debugging` → 此 Firefox → 临时载入 `manifest.json`.
没装扩展时按窗口标题猜站点, 精度差一些.

<details>
<summary>卸载</summary>

```sh
systemctl --user disable --now hx-tokeid
rm -f ~/.config/systemd/user/hx-tokeid.service ~/.mozilla/native-messaging-hosts/hx_tokei_host.json ~/.config/mozilla/native-messaging-hosts/hx_tokei_host.json
kpackagetool6 --type KWin/Script -r hx-tokei
rm ~/.local/bin/hx-tokei ~/.local/bin/hx-tokeid ~/.local/bin/hx_tokei_host
```

数据在 `~/.local/share/hx-tokei/`, 配置在 `~/.config/hx-tokei/`, 按需删除.

</details>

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

<details open>
<summary><code>config.json</code></summary>

```json
{"timezone": "Asia/Shanghai", "idleMinutes": 5,
 "sites": {"minMinutes": 15, "top": 10},
 "wakatime": {"enabled": false, "heartbeatSeconds": 120}}
```

</details>

<details>
<summary><code>rules.json</code>: 分类规则</summary>

在内置 `rules/default.json` 之前生效, 先匹配者胜. 每条规则按 `class` (窗口类, 可写 `@terminals` `@browsers` 引用别名), `title`, `cmd` (终端前台进程命令行) 正则匹配, 给出 `category`. `sites` 定义站点的域名, 显示名和分类:

```json
{"rules": [{"category": "AI 协作", "class": "@terminals", "cmd": "(^|/)mytool(\\s|$)"}],
 "sites": [{"key": "bilibili.com", "name": "B 站", "category": "视频", "domains": ["bilibili.com", "b23.tv"]}]}
```

终端里跑 claude, codex, aider 等算 "AI 协作"; 改完执行 `hx-tokei reclassify`.

</details>

<details>
<summary><code>privacy.json</code>: 黑名单, 别名, 公开范围</summary>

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

</details>

## 集成

- **灵动岛**: 守护进程注册 `org.hx.Island1.Provider.tokei`, 对象 `/org/hx/Island1/Provider`. `Cards()` 返回一张今日合计卡片; 只在有打开的时间段时限频发 `Changed()`.
- **WakaTime**: 在 config.json 打开 `wakatime.enabled` 后, 每个结束的时间段按 `heartbeatSeconds` 补发心跳给 `wakatime-cli`. AI 协作记为 category `ai coding`; VS Code 系编辑器有自己的插件, 跳过. 找不到 `wakatime-cli`, 或 `~/.wakatime.cfg` 不存在/没有 api_key 且没有 `WAKATIME_API_KEY` 时, 守护进程记一条警告后不发心跳, 其余照常.

## 项目进展

<p align="center"><img src="https://raw.githubusercontent.com/HengXin666/HX-Tokei/readme-stats/stats.svg" width="100%" alt="项目进展: 提交数, 合入的 PR, 净增代码行, 活跃天数, 以及净代码行随时间的折线 (由 readme-stats 工作流每周和每次合入后从 git 历史重画)"></p>

## 路线图

- [x] KWin 脚本 + `hx-tokeid` 事件驱动记录, 空闲, 锁屏, 休眠不计时 ([#1](https://github.com/HengXin666/HX-Tokei/issues/1))
- [x] 分类规则, 终端前台命令识别 AI 协作, `reclassify` 重算历史 (#1)
- [x] Firefox 扩展与网站榜, B 站按页面类型拆分 (#1)
- [x] 隐私黑名单与 `export --public` (#1)
- [x] 灵动岛今日卡片, WakaTime 心跳 (#1)
- [x] AppImage 打包与 CI 产物 ([#3](https://github.com/HengXin666/HX-Tokei/issues/3)), 看板娘图标 ([#7](https://github.com/HengXin666/HX-Tokei/issues/7))
- [ ] 下一步还没有排期; 想要的功能请开 issue 说用在什么场景

## 开发

```sh
cmake -B build -G Ninja && cmake --build build && ctest --test-dir build --output-on-failure
build/src/daemon/hx-tokeid --simulate fixtures/demo.jsonl --db /tmp/demo.db --config fixtures/config --wakatime-dry-run
```

`--simulate` 回放事件文件, 不连 D-Bus 也不碰真实数据, `tests/simulate_e2e.sh` 用它做端到端检查; 上面的终端截图就是回放 `fixtures/demo.jsonl` 后 `hx-tokei today` 和 `hx-tokei sites` 的输出.

| 目录 | 内容 |
|---|---|
| `src/core` | 时间段状态机, 分类规则, 站点, 隐私, 聚合与报表, SQLite 存储, WakaTime 心跳格式 |
| `src/daemon` | `hx-tokeid`: D-Bus 服务, Wayland 空闲, 会话监听, 灵动岛 Provider, 回放模式 |
| `src/cli` | `hx-tokei`: 报表命令, `doctor`, Firefox native messaging 宿主 |
| `kwin/hx-tokei` | KWin 脚本, 推活动窗口 |
| `browser/firefox` | 上报当前站点的扩展 |
| `rules/default.json` | 内置分类规则与站点表 |
| `packaging/` | 安装脚本, 用户服务, AppImage 打包 |
| `tests/` | 9 组单元测试与回放端到端 |
| `docs/assets/` | README 卡片: `showcase.json` 是它们的来源 |

## 参与贡献

1. 先开 issue 说清楚要解决什么, 附上 `hx-tokei doctor` 的输出或能复现的事件回放 (`fixtures/*.jsonl`).
2. 从 `main` 开分支, 改动附测试; 本地 `ctest` 通过.
3. PR 正文写 `## Why` 和 `Closes #N`, `appimage` 工作流通过后 squash 合入.

改 README 卡片时编辑 `docs/assets/showcase.json`, 再按 HX-Home 的 `hx-readme-showcase` skill 重新生成, 不要手改生成的 SVG.

## 许可

[MIT](LICENSE)

<p align="center"><img src="docs/assets/art/sticker.png" width="96" alt="HX-Tokei 看板娘: 举着秒表指向上升的曲线"><br><sub>头图与贴纸里是 HXLoLi 博客的看板娘, 她在把每个窗口的时间缠到表盘上</sub></p>
