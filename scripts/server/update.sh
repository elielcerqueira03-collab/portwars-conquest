#!/usr/bin/env bash
set -euo pipefail

if [[ "${EUID}" -ne 0 ]]; then
  echo "Execute como root: sudo ./scripts/server/update.sh"
  exit 1
fi

BASE_DIR="/opt/portwars"
SERVICE_NAME="portwars-server"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PKG_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"

systemctl stop "${SERVICE_NAME}" || true
install -m 0755 "${PKG_ROOT}/portwars_server" "${BASE_DIR}/portwars_server"
cp -a "${PKG_ROOT}/data/." "${BASE_DIR}/data/"
cp -a "${PKG_ROOT}/scripts/server/." "${BASE_DIR}/scripts/server/"
chown -R portwars:portwars "${BASE_DIR}"

install -m 0644 "${PKG_ROOT}/scripts/server/portwars-server.service" "/etc/systemd/system/${SERVICE_NAME}.service"
systemctl daemon-reload
systemctl start "${SERVICE_NAME}"
systemctl status "${SERVICE_NAME}" --no-pager || true