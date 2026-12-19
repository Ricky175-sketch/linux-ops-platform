# 多阶段构建：ubuntu:24.04 编译（含测试） -> ubuntu:24.04 运行
# 依赖全部来自 apt 系统包（见 ADR-010），避免构建时访问 GitHub。
# 注意：不要加 `# syntax=docker/dockerfile:1`，该指令会额外拉取 docker/dockerfile 镜像，
# 国内镜像源可能返回 403 导致构建失败；BuildKit 内置前端已满足需要。
#
# 基础镜像可用 --build-arg BASE_IMAGE=<镜像> 覆盖（默认官方 ubuntu:24.04）。
# 国内网络直连 Docker Hub 不稳定时，Makefile / docker-compose 默认通过镜像站拉取。

ARG BASE_IMAGE=ubuntu:24.04

# ============================ 编译阶段 ============================
FROM ${BASE_IMAGE} AS build
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        g++ cmake ninja-build \
        libyaml-cpp-dev libspdlog-dev libfmt-dev nlohmann-json3-dev \
        libgtest-dev libgmock-dev \
        libmosquitto-dev libcurl4-openssl-dev libssl-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build
COPY CMakeLists.txt ./
COPY src ./src
COPY tests ./tests
RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build

# ============================ 测试阶段 ============================
FROM build AS test
RUN ctest --test-dir build --output-on-failure

# ============================ 运行阶段 ============================
FROM ${BASE_IMAGE} AS runtime
ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
        libyaml-cpp0.8 libspdlog1.12 libfmt9 \
        libmosquitto1 libcurl4t64 libssl3t64 \
        ca-certificates tzdata \
    && rm -rf /var/lib/apt/lists/*

COPY --from=build /build/build/lops-agent /usr/local/bin/lops-agent
COPY packaging/config.yaml /etc/lops/agent.yaml

# 阶段 1 需要读取 /proc/[pid] 与 statvfs，以 root 运行；阶段 3 沙箱执行时再降权
ENTRYPOINT ["/usr/local/bin/lops-agent"]
CMD ["--config", "/etc/lops/agent.yaml"]
