"""Gọi một API của bo Home qua HTTP LAN. Mặc định chỉ đọc trạng thái."""
import argparse
import getpass
import http.client
import ipaddress
import json
import os
import sys

STATES = {
    "status": (),
    "sensors": (),
    "fan": ("ON", "OFF"),
    "led": ("ON", "OFF"),
    "door": ("OPEN", "CLOSE"),
    "buzzer": ("TEST",),
}


def request_home(ip, device, state, api_key, door_key=None):
    if device not in STATES or state not in (STATES[device] or (None,)):
        raise ValueError("Sai thiết bị hoặc trạng thái")
    headers = {"X-API-Key": api_key}
    if device == "door":
        if not door_key:
            raise ValueError("Thiếu X-Door-Key")
        headers["X-Door-Key"] = door_key
    body = None
    if state:
        body = json.dumps({"state": state})
        headers["Content-Type"] = "application/json"
    client = http.client.HTTPConnection(str(ipaddress.IPv4Address(ip)), timeout=5)
    try:
        client.request("POST" if state else "GET", "/api/" + device, body, headers)
        response = client.getresponse()
        return response.status, json.loads(response.read())
    finally:
        client.close()


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    sys.stderr.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("ip", type=ipaddress.IPv4Address)
    parser.add_argument("device", nargs="?", default="status", choices=STATES)
    parser.add_argument("state", nargs="?", type=str.upper)
    args = parser.parse_args()
    if args.state not in (STATES[args.device] or (None,)):
        parser.error("Trạng thái hợp lệ cho thiết bị này " + str(STATES[args.device]))
    api_key = os.getenv("HOME_API_KEY") or getpass.getpass("X-API-Key > ")
    door_key = None
    if args.device == "door":
        door_key = os.getenv("HOME_DOOR_KEY") or getpass.getpass("X-Door-Key > ")
    try:
        status, result = request_home(args.ip, args.device, args.state, api_key, door_key)
    except (OSError, ValueError, http.client.HTTPException) as error:
        sys.exit(str(error))
    print("HTTP", status)
    print(json.dumps(result, ensure_ascii=False, indent=2))
    if status != 200:
        sys.exit(1)


if __name__ == "__main__":
    main()
