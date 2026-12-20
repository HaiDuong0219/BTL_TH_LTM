#!/usr/bin/env bash
set -eu

if [[ -z "${LAN_IP:-}" ]]; then
    echo 'Usage: make run-lan LAN_IP=192.168.1.25 PORT=8080' >&2
    exit 1
fi
if [[ ! "$LAN_IP" =~ ^[0-9]+(\.[0-9]+){3}$ ]]; then
    echo 'LAN_IP must be a private IPv4 address.' >&2
    exit 1
fi

# Chọn địa chỉ nguồn Linux trên tuyến đến IP LAN của Windows.
if [[ -z "${BIND_IP:-}" ]]; then
    BIND_IP=$(ip -4 route get "$LAN_IP" | awk '{for(i=1;i<NF;i++) if($i=="src"){print $(i+1); exit}}')
fi
if [[ -z "$BIND_IP" ]]; then
    echo 'Cannot detect Linux address. Supply BIND_IP manually.' >&2
    exit 1
fi
if [[ "$1" == demo-lan ]]; then
    exec python3 tests/demo_game.py ./build/server "$2" --lan "$LAN_IP" "$BIND_IP"
fi
exec ./build/server --lan "$LAN_IP" "$BIND_IP" "$2"
