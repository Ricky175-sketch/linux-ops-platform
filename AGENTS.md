# AGENTS.md — AI 协作助手的项目上下文

> 新会话开始时先完整阅读本文件，再按需阅读 `docs/01-需求与架构设计.md` 与 `docs/02-分阶段实施计划.md`。
> **维护规则**：每完成一个阶段或做出重要决策，必须更新本文件的「当前进度」与「决策记录」，并同步 `docs/02` 的进度表。

## 1. 项目是什么

**基于 C++ 的 Linux 设备监控与自动化运维平台**（目录 `linux-ops-platform`）。

- C++ Agent 运行在 Linux 设备上，读取 /proc 采集 CPU / 内存 / 磁盘 / 负载 / 网络 / 进程指标，通过 MQTT（主）与 HTTP（兜底）上报。
- Go 后端负责设备注册鉴权、状态管理、指令下发、告警规则与自动处置，暴露带 `device_id` 标签的 `/metrics` 供 Prometheus 拉取。
- Prometheus / Alertmanager / Grafana 负责监控告警；告警 webhook 回到后端，自动下发运维脚本。
- Vue3 管理后台；Python pytest 做集成 / 模拟 / 压测；Docker + Jenkins 做构建、测试、部署。

**定位**：项目所有者的 C++ 方向校招项目，C++ Agent 是技术深度核心，其它组件用于形成完整闭环。

## 2. 与项目所有者的协作约定

- 所有者要求**参与每一步**。每个阶段 / 模块开始前，先给出设计方案（目标、接口、数据结构、文件清单、验收标准），等确认后再写代码。
- 代码由你编写；每个关键模块完成后，用中文解释设计取舍以及面试时可以讲的点。
- 不要在未告知的情况下修改已确认的设计决策（见第 8 节）；需要变更时先说明理由并征得同意。
- 代码标识符用英文，注释用中文；遵循仓库内的 `.clang-format`、`.golangci.yml`、前端 eslint 配置。
- 提交信息使用 Conventional Commits（feat / fix / docs / refactor / test / ci / chore），描述可用中文。
- 阶段结束时：更新 `docs/02` 的进度表、本文件的进度与决策记录，然后 git 提交。
- 回答保持简洁直接，技术判断以事实为准，不为讨好而附和。

## 3. 技术栈

| 层 | 技术 |
|---|---|
| Agent | C++20、CMake、g++ 13+、epoll + timerfd + signalfd、线程池、libmosquitto、libcurl、OpenSSL、nlohmann/json、yaml-cpp、spdlog、GoogleTest |
| Broker | Mosquitto 2.x（密码 + ACL） |
| 后端 | Go 1.23+、gin、paho.mqtt.golang、GORM、golang-migrate、prometheus/client_golang、viper、slog、golang-jwt、bcrypt、gorilla/websocket、swaggo、testify |
| 存储 | MySQL 8（元数据）、Prometheus（时序）、Redis（仅多实例阶段） |
| 监控 | Prometheus、Alertmanager、Grafana |
| 前端 | Vue 3、Vite、TypeScript、Pinia、Vue Router、Element Plus、ECharts |
| 测试 | GoogleTest、go test、pytest + requests + paho-mqtt |
| CI/CD | Jenkins LTS、Docker 多阶段构建、docker-compose |

## 4. 目录结构（规划）

```
linux-ops-platform/
├── AGENTS.md                 # 本文件
├── README.md
├── docs/                     # 设计文档、实施计划、API 文档
├── agent/                    # C++ Agent
│   ├── CMakeLists.txt
│   ├── src/                  # app/ core/ collectors/ comm/ exec/ upgrade/ config/ util/
│   ├── tests/
│   └── packaging/            # systemd unit、默认配置
├── backend/                  # Go 后端
│   ├── cmd/server/
│   ├── internal/             # config handler service repository mqtt command alert metrics auth ws
│   ├── migrations/
│   ├── configs/
│   ├── Makefile
│   └── Dockerfile
├── frontend/                 # Vue3 管理后台
├── tests/                    # Python：api/ e2e/ remediation/ load/
├── deploy/                   # docker-compose、mosquitto、prometheus、alertmanager、grafana 配置
├── ci/                       # Jenkinsfile、Dockerfile
└── 项目架构图.jpg            # 原始草图
```

## 5. 架构速览

**数据流**：Agent → MQTT → Mosquitto → Go 后端（内存快照 + MySQL）→ `/metrics` → Prometheus → Grafana；Alertmanager → webhook → 后端 → 自动处置指令 → Agent。

**MQTT 主题**

| 主题 | 方向 | 说明 |
|---|---|---|
| `agent/{device_id}/telemetry` | Agent → 后端 | 指标 JSON，QoS 1 |
| `agent/{device_id}/heartbeat` | Agent → 后端 | 心跳，QoS 1 |
| `agent/{device_id}/cmd_result` | Agent → 后端 | 指令结果，QoS 1 |
| `cmd/{device_id}` | 后端 → Agent | 指令（shell / script / upgrade / reload） |
| `cfg/{device_id}` | 后端 → Agent | 远程配置，retained |

**指令状态机**：pending → sent → acked → running → succeeded | failed | timeout | cancelled。

**端口**

| 服务 | 宿主机端口 |
|---|---|
| Go 后端 | 8080 |
| Mosquitto | 1883 |
| MySQL | 3306（按需暴露） |
| Prometheus | 9090 |
| Alertmanager | 9093 |
| Grafana | 3000 |
| Vue 前端（nginx） | 8088 |
| Jenkins | 8081 |

## 6. 开发环境注意

- 宿主机是 **macOS（Darwin）**。Agent 依赖 /proc，只能在 Docker（Linux 容器）或 Linux 虚拟机中编译与运行；不要尝试在 macOS 上直接编译运行 Agent。
- Agent 容器需要 `pid: host` 才能看到宿主机进程；容器内 `/proc/stat`、`/proc/meminfo` 反映宿主机整体，`/proc/[pid]` 默认只看到容器内进程。
- 容器内 `statvfs("/")` 看到的是 overlay 文件系统，如需宿主机磁盘统计，需绑定挂载宿主根目录（只读）后对该路径 statvfs。
- Jenkins 容器需要挂载 `/var/run/docker.sock` 才能操作宿主 Docker。
- 本机已安装 Docker Desktop 与 compose v2.34；运行任何 docker 命令前确认 Docker Desktop 已启动（`docker version` 能连上 daemon）。
- 直连 Docker Hub 超时，但 `~/.docker/daemon.json` 已配置阿里云镜像，拉取走镜像即可；镜像标签若拉取失败，优先换一个已知稳定标签。
- Mosquitto 镜像 `eclipse-mosquitto:2` 实际为 **2.1.4**。已实测的行为：`%c` / `%u` 只在 `pattern` 行替换；订阅阶段的 ACL 检查宽松（SUBACK 可能返回授权），真正的隔离在投递时按主题过滤；`Denied PUBLISH` 日志为 debug 级别（排查时临时加 `log_type debug`）；同一 client id 的新连接会踢掉旧连接，测试时注意订阅端与发布端不要同 id。验证 ACL 用「订阅方实际收到什么」的黑盒方法，不要依赖日志。
- mosquitto 启动时提示 passwd / acl 文件 world readable 的警告，当前版本仅警告不拒绝；若未来版本拒绝加载，改为容器启动时把文件复制到数据卷并修正属主。

## 7. 当前进度

| 阶段 | 名称 | 状态 |
|---|---|---|
| 0 | 工程脚手架 | 已完成，已验收（2026-12-18） |
| 1 | Agent 采集核心 | 未开始 |
| 2 | 通信最小闭环 | 未开始 |
| 3 | 指令下发与双通道 | 未开始 |
| 4 | 告警与自动处置 | 未开始 |
| 5 | 运维进阶 | 未开始 |
| 6 | 测试与 CI/CD | 未开始 |
| 7 | 打磨与面试准备 | 未开始 |

**已完成事项**：2026-12-15 完成需求与架构设计（docs/01）、分阶段实施计划（docs/02）、本文件；同日完成阶段 0 工程脚手架（compose 基础设施、Mosquitto 认证与 ACL、Grafana provisioning、lint 配置、git 初始化）。

## 8. 决策记录

| 编号 | 决策 | 理由 | 日期 |
|---|---|---|---|
| ADR-001 | 项目名保留「基于 C++」，C++ Agent 为深度核心 | 所有者主投 C++ 岗 | 2026-12-15 |
| ADR-002 | 指标经 Go 后端聚合后暴露 /metrics，Prometheus 拉取 | 设备常在 NAT 后只能主动上报；后端需全量数据做处置 | 2026-12-15 |
| ADR-003 | MySQL 存元数据，Prometheus 存时序，Redis 仅多实例引入 | 单实例下内存状态足够 | 2026-12-15 |
| ADR-004 | 指令通道：MQTT 为主 + HTTP 长轮询兜底 | 体现可靠性设计 | 2026-12-15 |
| ADR-005 | 告警自动处置、远程脚本执行、Agent 自升级、配置下发全部纳入，安排在阶段 4–5 | 所有者确认需要，可后续版本实现 | 2026-12-15 |
| ADR-006 | 前端采用 Vue3 管理后台 | 所有者选择 | 2026-12-15 |
| ADR-007 | Agent：C++20、epoll 事件循环 + 线程池、libmosquitto / libcurl / nlohmann / spdlog / GoogleTest；eBPF 作为进阶目标 | 所有者确认 | 2026-12-15 |
| ADR-008 | 部署使用 docker-compose，不用 k8s | 单机即可完整演示 | 2026-12-15 |
| ADR-009 | Mosquitto 核心版用共享账号 + 按 client id 的 ACL 隔离（`pattern` 行）；Dynamic Security 留进阶 | 先闭环再补强安全；`%c` 只在 pattern 行替换，user 块内的 topic 行不替换（已在 2.1.4 实测） | 2026-12-18 |
