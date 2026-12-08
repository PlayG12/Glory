# Glory

一个 2D 客户端/服务器游戏框架，当前处于离线开发阶段（服务器与客户端都跑在本机，通过回环地址通信）。

## 技术栈

- C++20 + CMake + MSVC 2022（x64）
- 客户端渲染：SDL3 + SDL_Renderer（2D）
- 网络：ENet（本地源码编译为静态库）
- 协议：自定义小端二进制协议

## 本地依赖

默认从 `D:/Libraries` 读取，完全离线，不下载任何依赖：

- SDL3：`D:/Libraries/SDL3-temp/SDL3-3.4.12`
- ENet：`D:/Libraries/enet-temp/enet-master`

如需更换位置，可在配置时覆盖 CMake 变量：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
  -DGLORY_LIBS_ROOT=D:/Libraries `
  -DGLORY_SDL3_DIR=D:/Libraries/SDL3-temp/SDL3-3.4.12 `
  -DGLORY_ENET_SOURCE_DIR=D:/Libraries/enet-temp/enet-master
```

## 构建

```powershell
cmake --preset windows-msvc
cmake --build --preset debug
```

或手动：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
```

产物位于 `build/bin`：`glory_server.exe`、`glory_client.exe`（SDL3.dll 会自动复制到同目录）。

## 运行

先启动服务器，再启动客户端：

```powershell
build\bin\glory_server.exe
build\bin\glory_client.exe
```

可选参数：

- 服务器：`--port 7777`、`--max-clients 32`
- 客户端：`--host 127.0.0.1`、`--port 7777`

服务器启动后可在控制台输入指令：

- `help`：显示指令列表
- `status`：查看运行时长、tick、在线人数、端口
- `players`：列出在线玩家及位置
- `kick <玩家ID>`：踢出指定玩家
- `/surroundings fire|none`：设置主界面附加特效（火焰 / 无），实时广播到全服
- `stop` / `quit` / `exit`：关闭服务器

客户端启动后即与服务器保持连接（主界面也会接收全服广播），进入靶场只是切换到游戏场景。

启动后先进入主界面：`大厅` 暂未开放（点击提示敬请期待），`角色` 进入角色选择页，`靶场` 进入当前测试地图，`退出游戏` 关闭客户端。

角色页面：选择页展示格洛里恩与 3 个占位角色，点击格洛里恩进入角色详情；详情页左侧为基础数据，中间为普通攻击与 Q/E/R 的技能图标与名称，点击图标后下方显示对应的技能说明，右侧暂时留空。两个页面左上角均有返回按钮（`ESC` 也可逐级返回）。

靶场内操作：`WASD` / 方向键移动，鼠标指向决定朝向；鼠标左键普通攻击（正前方 150° 火焰拖尾横扫，冷却 0.8 秒），`ESC` 返回主界面。

技能采用与《英雄联盟》一致的瞄准方式：按 `Q` / `E` / `R` 进入对应技能的瞄准（显示白色射程与落点指示器），再按鼠标左键释放；瞄准中按鼠标右键或 `ESC` 取消。双击同一技能键可跳过瞄准，直接快速释放该技能。技能冷却期间无法进入瞄准，也无法快速释放。

- `Q` 主要技能：在鼠标位置召唤半径 1.4m 的火焰法阵（最远释放距离 5m），对范围内目标造成伤害，冷却 5 秒
- `E` 次要技能：朝面向方向冲刺 4m，撞击路径上的目标造成伤害，带白色渐隐拖尾，冷却 4 秒
- `R` 核心技能：以自身为中心半径 1.2m 的火焰爆发（由内向外快速喷发），冷却 6 秒

地图中心有一个无限生命靶子；普通攻击的刀锋实际扫过目标（覆盖其半径的 1/3）时才判定命中并触发闪亮反馈。

## 目录结构

```
src/
├─ shared/                  # 客户端与服务器共用
│  └─ include/glory/shared/
│     ├─ config.h           # 协议版本、tick、世界与玩家参数
│     ├─ math.h             # Vec2 基础数学
│     └─ protocol.h         # 消息结构与二进制序列化
├─ engine/                  # 与具体玩法无关的引擎层
│  ├─ include/glory/engine/
│  │  ├─ log.h              # 日志
│  │  ├─ net.h              # ENet 封装（peer id 映射）
│  │  └─ render.h           # SDL3 窗口/2D 渲染封装
├─ server/                  # 权威服务器
│  └─ src/
│     ├─ main.cpp           # 60Hz 固定步长主循环
│     ├─ game_server.h/.cpp # 连接管理、玩家模拟、快照广播
└─ client/                  # 客户端
   └─ src/main.cpp          # 输入采集、快照平滑、渲染
```

## 通信流程

```
客户端 --Hello(协议版本)--> 服务器
客户端 <--Welcome(玩家ID/世界参数)-- 服务器
客户端 --Input(60Hz, 不可靠)--> 服务器
客户端 <--Snapshot(30Hz, 不可靠)-- 服务器
客户端 --Action(攻击/技能, 可靠)--> 服务器
客户端 <--AttackEvent(攻击者/方向, 可靠)-- 服务器
客户端 <--SkillEvent(技能类型/位置, 可靠)-- 服务器
```

玩家 ID 直接使用网络连接的 peer id；服务器以 60Hz 推进模拟，30Hz 广播快照；客户端收发在独立信道（控制信道可靠、状态信道不可靠）。

## 后续可扩展方向

- 接入 Box2D（`D:/Libraries/box2d-temp/box2d-3.1.1`）
- 快照插值/外推与本地预测、服务器回滚
- 资源与精灵系统、动画、相机
- 场景/实体管理（ECS）
- 断线重连与大厅匹配
