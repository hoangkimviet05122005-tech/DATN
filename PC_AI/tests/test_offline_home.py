"""Chạy HTTP thật trên loopback. Không liên lạc với bo hoặc dịch vụ ngoài."""
import json
import shutil
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from threading import Thread

import httpx
import pytest

from config import ROOT, Config
from components.ai_engine import Assistant
from components.home import Home
from components.home_commands import HOME_COMMANDS
from components.memory_manage import Memory


@pytest.fixture
def offline(tmp_path, monkeypatch):
    shutil.copy(ROOT / "data/faq.json", tmp_path)
    calls = []

    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            device = self.path.removeprefix("/api/")
            key = self.headers.get("X-API-Key")
            assert self.headers.get("X-Door-Key") is None
            state = None
            if self.command == "POST":
                assert self.headers["Content-Type"] == "application/json"
                state = json.loads(self.rfile.read(int(self.headers["Content-Length"])))["state"]
            calls.append((self.command, self.path, state))
            data = {"success": True, "device": device, "state": state,
                    "led": "ON", "fan": "OFF", "door": "UNKNOWN",
                    "sample_age_ms": 50, "dht_valid": True, "temperature": 28,
                    "humidity": 60, "gas_mv": 1300, "gas_ready": True}
            body = json.dumps(data).encode()
            self.send_response(200 if key == "local-test" else 401)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        do_POST = do_GET

        def log_message(self, *args):
            pass

    def no_cloud(*args, **kwargs):
        pytest.fail("Không được gọi Claude khi xử lý lệnh Home")

    monkeypatch.setattr(httpx, "post", no_cloud)
    with ThreadingHTTPServer(("127.0.0.1", 0), Handler) as server:
        class LocalOnly(httpx.HTTPTransport):
            def handle_request(self, request):
                assert request.url.host == "127.0.0.1"
                request.url = request.url.copy_with(port=server.server_port)
                return super().handle_request(request)

        thread = Thread(target=server.serve_forever, daemon=True)
        thread.start()
        config = Config(home_ip="127.0.0.1", api_key="local-test", door_key="",
                        claude_key="never-used", claude_model="never-used")
        home = Home(config, LocalOnly())
        try:
            yield Assistant(config, Memory(tmp_path, 100), home), calls
        finally:
            home.client.close()
            server.shutdown()
            thread.join()


def test_all_offline_phrases(offline):
    bot, calls = offline
    assert sum(map(len, HOME_COMMANDS.values())) == 30
    for group, phrases in HOME_COMMANDS.items():
        device, action = group.split("_")
        if device in ("read", "status"):
            expected = [("GET", "/api/sensors" if device == "read" else "/api/status", None)]
        else:
            devices = ["led", "fan"] if device == "both" else [device]
            expected = [("POST", "/api/" + d, action.upper()) for d in devices]
        for phrase in phrases:
            for text in [phrase, "Tiểu Trí ơi, " + phrase + " giúp anh nhé!"]:
                calls.clear()
                answer = bot.respond(text, "bot")
                assert calls == expected, text
                assert "từ chối" not in answer and "chưa nhận" not in answer
                if group == "read_climate":
                    assert "28" in answer and "60" in answer and "1300" not in answer
                assert not bot.pending
    assert not bot.memory.list_questions()["new_questions"]


def test_interrupt_learning_and_reject_ambiguous(offline):
    bot, calls = offline
    bot.respond("Con mèo của anh tên gì?", "bot")
    assert "bật đèn" in bot.respond("Nhà ơi bật đèn cho anh", "bot")
    assert "tắt quạt" in bot.respond("Nhà tắt quạt", "bot")
    assert calls == [("POST", "/api/led", "ON"), ("POST", "/api/fan", "OFF")]
    assert not bot.pending
    cases = ["Đừng bật đèn", "Không bật cả đèn và quạt", "Bật đèn chưa?",
             "Tắt quạt hay bật đèn", "Bật quả", "Nếu nóng thì bật quạt", "Mở cửa"]
    for i, phrase in enumerate(cases):
        bot.respond(phrase, str(i))
    assert len(calls) == 2


def test_both_partial_failure():
    def respond(req):
        if req.url.path == "/api/led":
            return httpx.Response(200, json={"success": True, "device": "led", "state": "OFF"})
        raise httpx.ReadTimeout("offline")
    home = Home(Config(home_ip="127.0.0.1", api_key="example"), httpx.MockTransport(respond))
    try:
        result = home.execute("both", "OFF")
        assert "đã tắt đèn" in result and "Quạt" in result and "chưa nhận" in result
        assert "đã tắt quạt" not in result
    finally:
        home.client.close()
