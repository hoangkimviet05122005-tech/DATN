import json
import re

from config import ROOT
from .memory_manage import normalize_text, remove_accent

# Chỉ những thao tác đã khai báo mới được gọi sang bo Home.
ACTIONS = {
    "led_on": ("led", "ON"), "led_off": ("led", "OFF"),
    "fan_on": ("fan", "ON"), "fan_off": ("fan", "OFF"),
    "both_on": ("both", "ON"), "both_off": ("both", "OFF"),
    "buzzer_test": ("buzzer", "TEST"),
    "status_all": ("status", "all"), "status_led": ("status", "led"),
    "status_fan": ("status", "fan"), "status_door": ("status", "door"),
    "read_temp": ("sensors", "temp"), "read_humidity": ("sensors", "humidity"),
    "read_gas": ("sensors", "gas"), "read_climate": ("sensors", "climate"),
    "read_all": ("sensors", "all"),
}


def clean_command(text):
    text = remove_accent(normalize_text(text))
    text = re.sub(r"^(?:(?:tieu tri oi|tro ly oi|em oi|em|hay|lam on|giup anh|cho anh) )+", "", text)
    text = re.sub(r"(?: (?:giup|ho|cho|dum) (?:anh|toi|minh|em|tui))?(?: (?:nhe|di|nao|voi|a))*$", "", text)
    return text


def normalize_home_command(command):
    # Không bỏ từ phủ định. Chỉ so khớp toàn bộ câu với các mẫu lệnh.
    command = re.sub(r"^(?:(?:nha oi|nha|tieu tri|anh muon|toi muon|hay|em|lam on) )+", "", command)
    command = re.sub(r"^(bat|mo|tat) (?:cai |chiec |bong )?(quat|den)(?: dien| led)?(?: len)?$",
                     r"\1 \2", command)
    command = re.sub(r"^(bat|mo|tat) (?:ca )?(?:quat va den|den va quat)$",
                     r"\1 ca den va quat", command)
    return command.replace("mo ca den va quat", "bat ca den va quat")


def load_commands(groups):
    commands = {}
    for name, phrases in groups.items():
        if name not in ACTIONS or not isinstance(phrases, list):
            raise ValueError(f"Nhóm lệnh Home không hợp lệ: {name}")
        for phrase in phrases:
            command = normalize_home_command(clean_command(phrase))
            if not command or command in commands or command in ("mo cua", "dong cua"):
                raise ValueError(f"Lệnh trùng hoặc không hợp lệ: {phrase}")
            commands[command] = ACTIONS[name]
    return commands


HOME_COMMANDS = json.loads((ROOT / "data/home_commands.json").read_text(encoding="utf8"))
commands = load_commands(HOME_COMMANDS)


def find_action(command):
    return commands.get(normalize_home_command(command))
