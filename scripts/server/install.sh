#!/usr/bin/env bash
set -euo pipefail

if [[ "${EUID}" -ne 0 ]]; then
  echo "Execute como root: sudo ./scripts/server/install.sh"
  exit 1
fi

BASE_DIR="/opt/portwars"
SERVICE_NAME="portwars-server"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PKG_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

id -u portwars >/dev/null 2>&1 || useradd --system --home "${BASE_DIR}" --shell /usr/sbin/nologin portwars
mkdir -p "${BASE_DIR}/data" "${BASE_DIR}/scripts/server"

install -m 0755 "${PKG_ROOT}/portwars_server" "${BASE_DIR}/portwars_server"
cp -a "${PKG_ROOT}/data/." "${BASE_DIR}/data/"
cp -a "${PKG_ROOT}/scripts/server/." "${BASE_DIR}/scripts/server/"
chown -R portwars:portwars "${BASE_DIR}"

if command -v iptables >/dev/null 2>&1; then
  iptables -C INPUT -p udp --dport 47900:47932 -j ACCEPT 2>/dev/null || iptables -I INPUT -p udp --dport 47900:47932 -j ACCEPT
  if command -v netfilter-persistent >/dev/null 2>&1; then
    netfilter-persistent save || true
  elif command -v iptables-save >/dev/null 2>&1; then
    mkdir -p /etc/iptables
    iptables-save > /etc/iptables/rules.v4 || true
  fi
fi

install -m 0644 "${PKG_ROOT}/scripts/server/portwars-server.service" "/etc/systemd/system/${SERVICE_NAME}.service"
systemctl daemon-reload
systemctl enable --now "${SERVICE_NAME}"
systemctl status "${SERVICE_NAME}" --no-pager || true