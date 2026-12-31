# 升级

按 HX-Home `wiki/shared/upgrade-contract.md`. 换版不丢数据, 失败自己回到上一版, 本机不编译.

## 产物

- `HX-Tokei-<版本>-x86_64.AppImage`: 里面是 `hx-tokeid` (守护进程), `hx-tokei` (CLI 和 Firefox 宿主), 内置规则, KWin 脚本, Firefox 扩展, 单元模板和 `hx-tokeid-launch`
- `hx-appimage-install.sh`: HX-UI-Qt 的共享换版脚本, 版本跟 `CMakeLists.txt` 里钉的 HX-UI-Qt 标签走
- `install-appimage.sh`: 本仓库 `packaging/install-appimage.sh`
- `SHA256SUMS`: 覆盖上面三个文件

都由 `.github/workflows/appimage.yml` 产出: 每次合入是 Actions 产物, 打 `v<版本>` 标签时发 Release (版本必须等于 `project(VERSION)`). 发版前 CI 跑完单元测试, 回放端到端, 安装脚本测试, 以及对 AppImage 本身的 `--self-test` 和 launcher 冒烟.

## 安装位置

`packaging/install-appimage.sh` (默认装最新 Release; `--tag vX.Y.Z` 指定版本; `--base file:///解压的产物目录` 装 Actions 产物):

1. 下载 `SHA256SUMS` 和 `hx-appimage-install.sh`, 校验后交给后者
2. `hx-appimage-install.sh install --self-test`: 下载 AppImage, 校验, 先跑 `<新版> --self-test` (内置规则能读, 临时库能迁移和读写, `hx-tokeid --version` 能跑); 失败就什么都不改. 通过后放成 `~/Apps/HX-Tokei-<版本>-x86_64.AppImage`, 用一次 rename 把软链 `~/Apps/HX-Tokei.AppImage` 切过去, 写换版记录 `~/Apps/.old/HX-Tokei.swap.json` (pending)
3. 上一版移进 `~/Apps/.old/`, 保留最近 3 份
4. `~/.local/share/hx-tokei/hx-tokeid-launch` 从新版里取出; 单元 `hx-tokeid.service` 的 ExecStart 就是它. 它跟着软链找当前那个 AppImage, 解包到 `~/.local/share/hx-tokei/builds/<文件名>/` (按 inode, 大小, mtime 判断是否要重解), 设 `APPIMAGE=<那个文件>` 后 exec 解包目录里的 `AppRun daemon`. 守护进程不从 FUSE 挂载点跑: 停单元会连带杀掉挂载进程, 守护进程退出时会 SIGBUS
5. KWin 脚本, 单元 (变了才 daemon-reload), Firefox 宿主清单, `~/.local/bin/hx-tokei` 和 `hx_tokei_host` 软链 (指向 `~/Apps/HX-Tokei.AppImage`)
6. 重启 `hx-tokeid`, 等它确认 (见回滚); 然后删掉不再保留的 AppImage 的解包目录, 以及 0.2.0 以前唯一的解包目录 `~/.local/share/hx-tokei/app`

从 0.1.0 升上来时 `~/Apps/HX-Tokei.AppImage` 是普通文件: 共享脚本把它留成 `~/Apps/.old/HX-Tokei-legacy-<时间>.AppImage`, 回滚可以回到它.

## 状态与版本

- `~/.local/share/hx-tokei/tokei.db` (SQLite, WAL): 版本号在 `PRAGMA user_version`, 迁移链在 `src/core/store.cpp` 的 `kChain`, 由 HX-UI-Qt 的 `migrateSqlite` 执行, 每一步和版本号在同一个事务里
  - 0.2.0 以前的库已经是 `user_version = 1`, 就是 v1 基线, 打开时不迁移, 不快照, 不改写
  - 要迁移时先 `VACUUM INTO tokei.db.pre-v<目标版本>` 拍快照, 保留最近 3 份
  - 版本比本版新 (降级后): 不迁移, 只读打开 (`PRAGMA query_only`), 查询照常, 不写入; 守护进程把新记的时间段只留在内存里 (退出即丢), `hx-tokei doctor` 的 database 一行给出原因; `reclassify` 拒绝
  - 打不开或迁移失败: 守护进程退出 (不确认换版, 见回滚), 文件原样不动
  - 删列, 删表, 改名分两次发版 (契约第 4 条)
- `~/.config/hx-tokei/` 下的 `config.json`, `rules.json`, `privacy.json`: 用户手写的配置, 程序只读不写
- `~/Apps/.old/HX-Tokei.swap.json`: 换版记录, HX-UI-Qt `swap_guard.h` 的格式 (schema 1), 由共享脚本和守护进程读写

## 回滚

- 手动: `packaging/install-appimage.sh rollback` (等于 `~/.local/share/hx-tokei/hx-appimage-install.sh rollback --app HX-Tokei --unit hx-tokeid.service`): 软链切回上一版, 重启 `hx-tokeid`, launcher 落到上一版的解包目录. 被回滚的版本记进 `rejected`, 之后不会再自动装, 要装加 `--force`
- 自动, 安装时: 重启后 60 秒 (`--timeout`) 内守护进程没有确认 (拿到总线名 `org.hx.Tokei1` 后调 `confirmSwap`) 或单元 failed, 就回滚并重启
- 自动, 守护进程自己: 启动时 `guardStartup` 计数没确认的启动; 新版第 3 次启动还没确认过, 它把上一版放回去, 以退出码 75 退出, `Restart=on-failure` 再起时 launcher 就跑上一版
- 换版记录看 `packaging/install-appimage.sh status`
- 数据库: 降级不需要动它 (新版写过的库旧版只读); 真要退回迁移前的数据, 停服务后用 `tokei.db.pre-v<N>` 换回 `tokei.db`

## 会话

- 换版重启 `hx-tokeid` 时: SIGTERM 让它关掉当前时间段并把内存里的时间段写库后退出, 不丢已记录的时间; KWin 脚本只在窗口切换时推送, 所以从停到新进程收到下一次窗口切换之间的时间不计入 (切一次窗口就接上)
- 灵动岛卡片和 `hx-tokei now` 在重启期间拿不到守护进程, 新进程注册总线名后恢复, 客户端不需要做什么
- WakaTime 心跳在重启期间暂停, 之后照常发
- 没有需要排空的长会话; 安装脚本不检查活动会话
