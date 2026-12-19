# linux-ops-platform 顶层 Makefile
# 所有 C++ 构建 / 测试均在 Docker 容器内完成，宿主机（macOS）无需安装工具链。

AGENT_IMAGE ?= linux-ops-platform/agent:dev
# 基础镜像：默认走国内可用的镜像站；网络畅通时可改为 ubuntu:24.04
AGENT_BASE_IMAGE ?= docker.m.daocloud.io/library/ubuntu:24.04
COMPOSE          ?= docker compose -f deploy/docker-compose.yml

.PHONY: help agent-build agent-test agent-dump agent-run infra-up infra-down infra-ps infra-logs

help:
	@echo "agent-build   构建 Agent 运行镜像 ($(AGENT_IMAGE))"
	@echo "agent-test    在容器内编译并运行 GoogleTest"
	@echo "agent-dump    采样两次后输出指标 JSON 并退出"
	@echo "agent-run     后台启动 Agent 并跟踪日志"
	@echo "infra-up      启动全部服务（基础设施 + Agent）"
	@echo "infra-down    停止并移除全部容器"
	@echo "infra-ps      查看容器状态"
	@echo "infra-logs    跟踪全部容器日志"

# ---------- Agent ----------

agent-build:
	docker build --build-arg BASE_IMAGE=$(AGENT_BASE_IMAGE) -t $(AGENT_IMAGE) agent/

# test 阶段复用 build 阶段的缓存，只在源码变化时重新编译；任一用例失败则构建失败
agent-test:
	docker build --build-arg BASE_IMAGE=$(AGENT_BASE_IMAGE) --target test -t $(AGENT_IMAGE)-test agent/

# 利用 compose 中 agent 服务的 pid: host 与 /host 挂载，对当前宿主环境采样
agent-dump:
	$(COMPOSE) run --rm --no-deps agent --dump

agent-run:
	$(COMPOSE) up -d agent
	$(COMPOSE) logs -f --tail=50 agent

# ---------- 基础设施 ----------

infra-up:
	$(COMPOSE) up -d

infra-down:
	$(COMPOSE) down

infra-ps:
	$(COMPOSE) ps

infra-logs:
	$(COMPOSE) logs -f --tail=100
