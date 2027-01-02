import os
import re
from dataclasses import dataclass
from pathlib import Path

from dotenv import load_dotenv

ROOT = Path(__file__).resolve().parent
load_dotenv(ROOT / ".env", interpolate=False)
os.environ["HF_HUB_OFFLINE"] = "1"
os.environ["HF_HUB_DISABLE_TELEMETRY"] = "1"

MATCH_PERCENT = 82
NEW_QUESTION_PERCENT = 60
MIN_GAP_PERCENT = 5


def read_claude_key():
    path = ROOT / "define_parameter.h"
    if path.is_file():
        content = path.read_text(encoding="utf-8-sig")
        match = re.search(r'(?m)^[ \t]*#define[ \t]+AKY_Claude[ \t]+"([^"\s]*)"', content)
        if match and match[1]:
            return match[1]
    return os.getenv("ANTHROPIC_API_KEY", "")


@dataclass(frozen=True)
class Config:
    data_dir: Path = ROOT / "data"
    model_dir: Path = ROOT / "models"
    host: str = os.getenv("PC_HOST", "127.0.0.1")
    bot_ip: str = os.getenv("BOT_IP", "")
    home_ip: str = os.getenv("HOME_IP", "")
    api_key: str = os.getenv("HOME_API_KEY", "")
    door_key: str = os.getenv("HOME_DOOR_KEY", "")
    admin_key: str = os.getenv("PC_ADMIN_KEY", "")
    device: str = os.getenv("STT_DEVICE", "auto")
    voice: str = os.getenv("TTS_VOICE", "Minh Quân")
    capacity: int = int(os.getenv("LEARNED_LIMIT", "100"))
    claude_key: str | None = None
    claude_model: str = os.getenv("CLAUDE_MODEL") or "claude-haiku-4-5-20251001"
