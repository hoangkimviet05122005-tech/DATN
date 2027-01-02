"""Cấu hình và quản lý trợ lý trên chính máy tính chạy server."""
import argparse
import getpass
import ipaddress
import secrets

import httpx
from dotenv import dotenv_values, set_key

from config import Config, ROOT


def setup():
    path = ROOT / ".env"
    if not path.exists():
        path.write_text((ROOT / ".env.example").read_text(encoding="utf8"), encoding="utf8")
    current = dotenv_values(path, interpolate=False)
    bot = input("IPv4 bo AI Assistant (Enter nếu chỉ thử trên PC) > ").strip()
    home = input("IPv4 bo Home (Enter nếu chưa có) > ").strip()
    values = {
        "BOT_IP": str(ipaddress.IPv4Address(bot)) if bot else "",
        "PC_HOST": "0.0.0.0" if bot else "127.0.0.1",
        "HOME_IP": str(ipaddress.IPv4Address(home)) if home else "",
    }
    if home:
        for name in ("HOME_API_KEY", "HOME_DOOR_KEY"):
            if name == "HOME_DOOR_KEY":
                value = getpass.getpass("HOME_DOOR_KEY (Enter giữ khóa cũ, dấu - để tắt quyền cửa) > ")
                value = value or current.get(name, "")
                if value in ("", "-"):
                    values[name] = ""
                    continue
            else:
                value = getpass.getpass(name + " (Enter để giữ khóa đã lưu) > ") or current.get(name, "")
            if not (16 <= len(value) <= 64 and all(33 <= ord(c) <= 126 for c in value)):
                raise SystemExit("Khóa cần 16–64 ký tự ASCII không có khoảng trắng.")
            values[name] = value
        if values["HOME_API_KEY"] == values["HOME_DOOR_KEY"]:
            raise SystemExit("Hai khóa của bo Home phải khác nhau.")
    else:
        values.update(HOME_API_KEY="", HOME_DOOR_KEY="")
    if not current.get("PC_ADMIN_KEY"):
        values["PC_ADMIN_KEY"] = secrets.token_hex(24)
    for name, value in values.items():
        set_key(str(path), name, value)
    print("Đã lưu .env. Khởi động lại server để áp dụng.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    for name in ["setup", "health", "knowledge", "learn"]:
        sub.add_parser(name)
    sub.add_parser("commands")
    sub.add_parser("allow").add_argument("state", choices=["OPEN", "CLOSE"])
    sub.add_parser("match").add_argument("question")
    args = parser.parse_args()
    if args.action == "setup":
        return setup()
    config = Config()
    if args.action == "commands":
        from components.home_commands import HOME_COMMANDS
        for group, phrases in HOME_COMMANDS.items():
            print(group, " | ", " · ".join(phrases))
        return
    if args.action == "match":
        from components.home_commands import clean_command, find_action
        from components.memory_manage import Memory
        action = find_action(clean_command(args.question))
        if action:
            print("Lệnh Home |", *action, "| Chỉ xem trước, chưa gửi HTTP")
            return
        match = Memory(config.data_dir, config.capacity).match_question(args.question)
        label = {"answer": "Trả lời", "clarify": "Hỏi lại", "new": "Câu mới"}
        print(f"{match.percent}% | {label[match.kind]} | {match.question}")
        return
    with httpx.Client(base_url="http://127.0.0.1:8000", timeout=5, trust_env=False) as client:
        if args.action == "health":
            print(client.get("/api/health").raise_for_status().json())
            return
        client.headers["X-Admin-Key"] = config.admin_key
        if args.action == "allow":
            result = client.post("/api/door/allow", json={"state": args.state})
        elif args.action == "learn":
            question = input("Câu hỏi > ")
            answer = input("Trả lời > ")
            result = client.post("/api/knowledge/learn", json={"question": question, "answer": answer})
        else:
            result = client.get("/api/knowledge")
        result.raise_for_status()
        data = result.json()
        if args.action == "knowledge":
            count = sum(map(len, data["home_commands"].values()))
            print(f"Câu gốc {len(data['core'])}, lệnh Home {count}, đã học {len(data['learned'])}/{data['limit']}")
            for item in data["learned"]:
                print(item["question"], "->", item["answer"], " | ", item["hits"])
            for item in data["new_questions"]:
                print(f"Chờ dạy ({item['percent']}%)", item["question"])
        else:
            print(data)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, httpx.HTTPError) as error:
        raise SystemExit(str(error)) from None
