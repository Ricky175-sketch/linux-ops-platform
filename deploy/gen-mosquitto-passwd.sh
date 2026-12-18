#!/usr/bin/env sh
# 根据 deploy/.env 生成 Mosquitto 密码文件 deploy/mosquitto/passwd。
# 使用官方镜像执行 mosquitto_passwd，本机无需安装 mosquitto。
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
ENV_FILE="$DIR/.env"
PASSWD_FILE="$DIR/mosquitto/passwd"

if [ ! -f "$ENV_FILE" ]; then
  echo "缺少 $ENV_FILE，请先执行: cp deploy/.env.example deploy/.env 并修改密码" >&2
  exit 1
fi

# 读取 .env 中的 KEY=VALUE（支持可选引号）
get_var() {
  grep -E "^$1=" "$ENV_FILE" | tail -n 1 | cut -d= -f2- \
    | sed -e 's/^"//' -e 's/"$//' -e "s/^'//" -e "s/'$//"
}

AGENT_USER="$(get_var MQTT_AGENT_USER)"
AGENT_PASSWORD="$(get_var MQTT_AGENT_PASSWORD)"
BACKEND_USER="$(get_var MQTT_BACKEND_USER)"
BACKEND_PASSWORD="$(get_var MQTT_BACKEND_PASSWORD)"

if [ -z "$AGENT_USER" ] || [ -z "$AGENT_PASSWORD" ] || [ -z "$BACKEND_USER" ] || [ -z "$BACKEND_PASSWORD" ]; then
  echo ".env 中 MQTT_* 变量不完整" >&2
  exit 1
fi

rm -f "$PASSWD_FILE"

# 第一条记录用 -c 新建文件，之后追加
docker run --rm -i -v "$DIR/mosquitto:/mosquitto/config" eclipse-mosquitto:2 \
  mosquitto_passwd -b -c /mosquitto/config/passwd "$AGENT_USER" "$AGENT_PASSWORD"
docker run --rm -i -v "$DIR/mosquitto:/mosquitto/config" eclipse-mosquitto:2 \
  mosquitto_passwd -b /mosquitto/config/passwd "$BACKEND_USER" "$BACKEND_PASSWORD"

chmod 644 "$PASSWD_FILE"
echo "已生成 $PASSWD_FILE"
