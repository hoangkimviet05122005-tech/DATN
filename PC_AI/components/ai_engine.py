import json
import re
import time
from dataclasses import dataclass
from datetime import datetime

import httpx

from config import read_claude_key
from .memory_manage import normalize_text
from .home_commands import clean_command, find_action

CANCEL = {"huy", "huy bo", "khong", "bo qua", "dung lai", "khong dong y"}
YES = {"dung", "dung roi", "dong y", "co", "xac nhan", "luu lai", "xac nhan luu lai"}
DOOR_ACTIONS = {"mo cua": "OPEN", "dong cua": "CLOSE"}


@dataclass
class Pending:
    kind: str
    expires: float
    question: str
    answer: str = ""
    percent: int = 0


class Assistant:
    # Các lượt thoại được xử lý tuần tự. Mỗi bot có trạng thái xác nhận riêng.
    def __init__(self, config, memory, home):
        self.config = config
        self.memory = memory
        self.home = home
        self.pending = {}
        self.door_permission = None

    def allow_door(self, action):
        self.door_permission = (action, time.monotonic() + 60)

    def door_allowed(self, action):
        permit = self.door_permission
        return (self.config.door_key and permit and permit[0] == action
                and time.monotonic() < permit[1])

    def ask_claude(self, text):
        # Chỉ gửi văn bản sau cụm gọi Claude. Không chuyển lệnh hay khóa Home.
        key = self.config.claude_key
        if key is None:
            key = read_claude_key()
        if not key or not self.config.claude_model:
            return None
        try:
            response = httpx.post(
                "https://api.anthropic.com/v1/messages",
                headers={"x-api-key": key, "anthropic-version": "2023-06-01"},
                json={"model": self.config.claude_model, "max_tokens": 240,
                      "system": 'Trả lời tiếng Việt dưới 220 ký tự. Chỉ trả JSON {"answer":"..."}. '
                                'Không điều khiển thiết bị hoặc xác nhận đã thực hiện thao tác.',
                      "messages": [{"role": "user", "content": text}]}, timeout=10)
            response.raise_for_status()
            answer = json.loads(response.json()["content"][0]["text"])["answer"]
            if isinstance(answer, str) and answer.strip():
                return answer.strip()[:240]
        except (httpx.HTTPError, ValueError, KeyError, IndexError, TypeError):
            pass
        return None

    def start_learning(self, session, question, percent):
        if len(question) > 200:
            return "Anh hỏi ngắn hơn giúp em nhé."
        self.memory.add_new_question(question, percent)
        self.pending[session] = Pending("learn", time.monotonic() + 90, question)
        return "Em chưa hiểu câu hỏi của anh. Anh có thể dạy em câu trả lời không? Hoặc anh nói hủy."

    def respond(self, text, session):
        text = text.strip()
        command = clean_command(text)
        now = time.monotonic()
        if not command:
            return "Em chưa nghe rõ, anh nói lại nhé."
        pending = self.pending.pop(session, None)
        if pending and pending.expires <= now:
            pending = None
        if pending and pending.kind == "clarify":
            if command in YES:
                return self.memory.get_answer(pending.answer) or "Câu này không còn trong bộ nhớ."
            if command in {"khong", "khong phai", "cau hoi moi"}:
                return self.start_learning(session, pending.question, pending.percent)
        if command in CANCEL:
            return "Em đã hủy."
        # Lệnh rõ ràng được xử lý ngay cả khi bot đang chờ học câu mới.
        action = find_action(command)
        if action:
            return self.home.execute(*action)
        if pending and pending.kind == "door":
            accepted = {prefix + pending.question for prefix in
                        ("xac nhan ", "anh xac nhan ", "toi dong y ", "anh dong y ")}
            if command in accepted and self.door_allowed(pending.answer):
                self.door_permission = None
                return self.home.control("door", pending.answer)
            return "Em đã hủy lệnh cửa vì chưa nhận đúng câu xác nhận."
        if pending and pending.kind == "confirm":
            if command in YES:
                self.memory.learn(pending.question, pending.answer)
                return "Em đã nhớ câu trả lời rồi."
            return "Em chưa lưu câu trả lời."
        if pending and pending.kind == "learn":
            if command not in DOOR_ACTIONS and command not in YES and len(text) <= 280:
                self.pending[session] = Pending("confirm", now + 90, pending.question, text)
                return f"Em sẽ nhớ câu trả lời là {text}. Anh nói xác nhận lưu lại hoặc hủy để bỏ qua."
            return "Em đã hủy lượt học. Anh nói lại yêu cầu nhé."
        if command in YES or command.startswith("xac nhan "):
            return "Hiện không có yêu cầu nào cần xác nhận."
        if command in DOOR_ACTIONS:
            state = DOOR_ACTIONS[command]
            if not self.door_allowed(state):
                return "Anh cần cấp quyền cho lệnh cửa trên máy tính trước."
            self.pending[session] = Pending("door", now + 30, command, state)
            name = "mở" if state == "OPEN" else "đóng"
            return f"Anh nói tôi đồng ý {name} cửa để tiếp tục."
        if re.search(r"\b(?:bat|mo|tat|dong|thu) (?:cai |bong )?(?:den|quat|cua|coi)\b", command):
            return "Em chưa thực hiện lệnh. Anh nói rõ từng thiết bị một nhé."
        if command in ("trang thai nha", "kiem tra trang thai", "trang thai thiet bi",
                       "quat co bat khong", "den co bat khong"):
            return self.home.status()
        if command.startswith("hoi claude "):
            question = " ".join(text.split()[2:])
            answer = self.ask_claude(question)
            return answer or self.memory.find_answer(question) or "Em chưa kết nối được Claude và chưa biết câu này."
        original = self.memory.questions.get(normalize_text(text))
        if original:
            return original
        if ("nhiet do" in command and "do am" in command) or command in ("doc cam bien", "kiem tra cam bien"):
            return self.home.sensors("all")
        for phrase, kind in (("nhiet do", "temp"), ("do am", "humidity"),
                             ("khi gas", "gas"), ("khi ga", "gas"), ("cam bien gas", "gas")):
            if phrase in command and "la gi" not in command:
                return self.home.sensors(kind)
        if command in ("may gio roi", "bay gio la may gio", "bay gio may gio", "may gio"):
            return datetime.now().strftime("Bây giờ là %H giờ %M phút.")
        if command in ("hom nay ngay bao nhieu", "hom nay la ngay bao nhieu", "hom nay la ngay may"):
            return datetime.now().strftime("Hôm nay là ngày %d tháng %m năm %Y.")
        match = self.memory.match_question(text)
        if match.kind == "answer":
            return self.memory.get_answer(match.question) or "Anh hỏi lại giúp em nhé."
        if match.kind == "clarify":
            self.pending[session] = Pending("clarify", now + 90, text, match.question, match.percent)
            return f"Ý anh là {match.question.rstrip('?')} phải không? Anh nói đúng hoặc không phải nhé."
        return self.start_learning(session, text, match.percent)
