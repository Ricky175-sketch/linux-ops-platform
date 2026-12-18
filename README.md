# 基于 C++ 的 Linux 设备监控与自动化运维平台

Linux 设备上的 C++ Agent 采集 CPU / 内存 / 磁盘 / 负载 / 网络 / 进程指标，通过 MQTT（主）/ HTTP（兜底）上报；Go 后端集中管理设备、下发指令、按告警自动处置；Prometheus / Grafana 负责监控告警；Vue3 管理后台；Docker + Jenkins 负责构建、测试、部署。

> 当前进度：阶段 0 · 工程脚手架。架构与计划见 `docs/`，AI 协作上下文见 `AGENTS.md`。

## 快速启动（基础设施）

前置：Docker Desktop 已启动。

```sh
cd deploy
cp .env.example .env          # 修改其中密码
./gen-mosquitto-passwd.sh     # 生成 Mosquitto 密码文件（依赖 docker）
docker compose up -d
```

启动后：

- Grafana：http://localhost:3000 （admin / `.env` 中的密码）
- Prometheus：http://localhost:9090
- Alertmanager：http://localhost:9093

## 目录

| 目录 | 内容 |
|---|---|
| `agent/` | C++ Agent（阶段 1 起） |
| `backend/` | Go 后端（阶段 2 起） |
| `frontend/` | Vue3 管理后台（阶段 3 起） |
| `tests/` | Python 测试（阶段 6 起） |
| `deploy/` | docker-compose 与各服务配置 |
| `ci/` | Jenkins 流水线（阶段 6 起） |
| `docs/` | 需求与架构设计、分阶段实施计划 |
