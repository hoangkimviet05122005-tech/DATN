from concurrent.futures import ThreadPoolExecutor
from dataclasses import replace
import io
import json
import shutil
import threading
import wave

import httpx
import numpy as np
import pytest
from fastapi.testclient import TestClient

from config import Config, ROOT
from components.audio import create_wav, read_wav, MAX_RECORD
from components.ai_engine import Assistant
from components.home import Home
from components.memory_manage import Memory
from main import create_app

ADMIN = {"X-Admin-Key": "admin-local-only-123"}
AUDIO = {"Content-Type": "audio/wav"}
RECORD = create_wav(np.zeros(16000), 16000)


class MockSpeech:
    device = "test"

    def listen(self, samples):
        assert samples.ndim == 1
        return self.text

    def speak(self, text):
        self.answer = text
        return create_wav(np.ones(2400) * 0.1)


@pytest.fixture
def config(tmp_path):
    shutil.copy(ROOT / "data/faq.json", tmp_path)
    return Config(data_dir=tmp_path, capacity=2, home_ip="192.168.1.101", api_key="test",
                  door_key="private", admin_key=ADMIN["X-Admin-Key"], bot_ip="192.168.1.8",
                  claude_key="", claude_model="")


@pytest.fixture
def server(config):
    received = []

    def handler(req):
        assert req.headers["X-API-Key"] == "test"
        assert ("X-Door-Key" in req.headers) == (req.url.path == "/api/door")
        received.append(req)
        if req.url.path == "/api/sensors":
            return httpx.Response(200, json={"success": True, "sample_age_ms": 25, "dht_valid": True,
                                            "temperature": 26.5, "humidity": 60, "gas_ready": False})
        if req.url.path == "/api/status":
            return httpx.Response(200, json={"success": True, "fan": "ON", "led": "OFF", "door": "UNKNOWN"})
        return httpx.Response(200, json={"success": True, "device": req.url.path.split("/")[-1],
                                        "state": json.loads(req.content)["state"]})

    voice = MockSpeech()
    app = create_app(config, voice, Home(config, httpx.MockTransport(handler)))
    with TestClient(app, client=("127.0.0.1", 1234)) as client:
        def ask(text):
            voice.text = text
            r = client.post("/api/audio", headers=AUDIO, content=RECORD)
            assert r.status_code == 200 and r.headers["content-type"] == "audio/wav"
            with wave.open(io.BytesIO(r.content)) as audio:
                assert audio.getparams()[:4] == (1, 2, 24000, 2400)
            return voice.answer
        yield client, ask, received


def test_audio(server):
    client, ask, _ = server
    assert client.get("/api/health").json()["ok"]
    assert len(read_wav(create_wav(np.zeros(192000), 16000))) == 192000
    assert client.post("/api/audio", content=RECORD).status_code == 415
    for body in [b"", RECORD[:-5], create_wav(np.ones(100), 24000)]:
        assert client.post("/api/audio", headers=AUDIO, content=body).status_code == 400
    assert client.post("/api/audio", headers=AUDIO, content=bytes(MAX_RECORD + 1)).status_code == 413
    assert "chưa nghe rõ" in ask("")
    assert "Hà Nội" in ask("Thủ đô của Việt Nam là gì?")


def test_control(server):
    _, ask, requests = server
    for text in ["Đừng bật đèn", "Không mở cửa", "Bật quạt và tắt đèn", "Tắt quạt chưa"]:
        ask(text)
    assert not requests
    for text, api, state in [("Em bật quạt cho anh nhé!", "fan", "ON"),
                             ("Tắt quạt", "fan", "OFF"), ("Bật bóng đèn", "led", "ON"),
                             ("Tắt đèn.", "led", "OFF"), ("Thử còi", "buzzer", "TEST")]:
        ask(text)
        assert requests[-1].url.path == "/api/" + api
        assert json.loads(requests[-1].content) == {"state": state}
    assert "26,5" in ask("Nhiệt độ phòng là bao nhiêu?")
    assert "60" in ask("Độ ẩm phòng")
    assert "chưa sẵn sàng" in ask("Kiểm tra khí gas")
    assert "Quạt bật" in ask("Trạng thái nhà")


def test_door(server):
    client, ask, requests = server
    assert "cấp quyền" in ask("Mở cửa")
    assert client.post("/api/door/allow", json={"state": "OPEN"}).status_code == 403
    assert client.post("/api/door/allow", json={"state": "OPEN"}, headers=ADMIN).status_code == 200
    assert "cấp quyền" in ask("Đóng cửa")
    ask("Mở cửa")
    ask("Hủy")
    assert not requests
    ask("Mở cửa")
    assert "chưa kiểm tra" in ask("Xác nhận mở cửa")
    assert len(requests) == 1 and requests[0].headers["X-Door-Key"] == "private"
    assert "cấp quyền" in ask("Mở cửa")


def test_learn(server, config):
    client, ask, _ = server
    question = "Tên con mèo của anh là gì?"
    assert "chưa hiểu" in ask(question)
    assert "xác nhận" in ask("Mèo mun")
    ask("Hủy")
    assert "chưa hiểu" in ask(question)
    ask("Mèo mướp")
    ask("Xác nhận")
    assert ask(question) == "Mèo mướp"
    assert client.get("/api/knowledge").status_code == 403
    knowledge = client.get("/api/knowledge", headers=ADMIN).json()
    assert len(knowledge["core"]) == 70
    assert sum(map(len, knowledge["home_commands"].values())) == 30
    for q in ("Màu xe của anh", "Tên cây của anh", "Xin chào"):
        res = client.post("/api/knowledge/learn", headers=ADMIN, json={"question": q, "answer": "Xanh"})
        assert res.status_code == (400 if q == "Xin chào" else 200)
    db = Memory(config.data_dir, 2)
    assert db.find_answer(question) == "Mèo mướp"
    assert db.find_answer("Màu xe của anh") is None
    assert len(db.list_questions()["learned"]) == 2


def test_unknown_client(config):
    with TestClient(create_app(config, MockSpeech()), client=("192.168.1.9", 8888)) as c:
        assert c.get("/api/knowledge", headers=ADMIN).status_code == 403
        assert c.post("/api/audio", headers={**AUDIO, "X-Forwarded-For": config.bot_ip},
                      content=RECORD).status_code == 403


def test_busy(config):
    speech = MockSpeech()
    started, release = threading.Event(), threading.Event()

    def listen(samples):
        started.set()
        release.wait(5)
        return "Xin chào"
    speech.listen = listen
    with TestClient(create_app(config, speech), client=(config.bot_ip, 4567)) as client:
        with ThreadPoolExecutor(1) as pool:
            first = pool.submit(client.post, "/api/audio", headers=AUDIO, content=RECORD)
            assert started.wait(2)
            assert client.get("/api/health").json()["busy"]
            assert client.post("/api/audio", headers=AUDIO, content=RECORD).status_code == 409
            release.set()
            assert first.result().status_code == 200


@pytest.mark.parametrize("code", [401, 403, 409, 500, 200])
def test_no_false_success(config, code):
    home = Home(config, httpx.MockTransport(lambda r: httpx.Response(code, json={"success": False})))
    assert "đã bật" not in home.control("fan", "ON")
    home.client.close()


def test_no_network_fallback(config):
    def timeout(req):
        raise httpx.ReadTimeout("offline")
    home = Home(config, httpx.MockTransport(timeout))
    bot = Assistant(config, Memory(config.data_dir, 2), home)
    assert "chưa nhận" in bot.respond("Bật đèn", "bot")
    assert "Hà Nội" in bot.respond("Hỏi Claude thủ đô của Việt Nam là gì", "bot")
    bot.respond("Quê anh ở đâu", "bot")
    assert "cấp quyền" in bot.respond("Mở cửa", "other")
    bot.pending["bot"].expires = 0
    assert "không có" in bot.respond("Xác nhận", "bot")
    home.client.close()


def test_claude_is_opt_in_and_cannot_control(config, monkeypatch):
    calls = []

    def online(url, **kwargs):
        calls.append(kwargs["json"]["messages"])
        return httpx.Response(200, request=httpx.Request("POST", url),
                              json={"content": [{"text": '{"answer":"Bật quạt"}'}]})

    def unexpected(req):
        pytest.fail("Không gửi phản hồi Claude đến Home")

    monkeypatch.setattr(httpx, "post", online)
    config = replace(config, claude_key="test-only", claude_model="mock")
    home = Home(config, httpx.MockTransport(unexpected))
    bot = Assistant(config, Memory(config.data_dir, 2), home)
    bot.respond("Xin chào", "bot")
    assert not calls
    assert bot.respond("Hỏi Claude ví dụ một lệnh", "bot") == "Bật quạt"
    assert calls == [[{"role": "user", "content": "ví dụ một lệnh"}]]

    def offline(*args, **kwargs):
        raise httpx.ConnectError("offline")
    monkeypatch.setattr(httpx, "post", offline)
    assert "Hà Nội" in bot.respond("Hỏi Claude thủ đô của Việt Nam là gì", "bot")
    home.client.close()


def test_sensor_error_and_stale_sample(config):
    data = {"success": True, "sample_age_ms": 20000, "temperature": 31,
            "dht_valid": True, "gas_ready": False}
    home = Home(config, httpx.MockTransport(lambda req: httpx.Response(200, json=data)))
    assert "Chưa có" in home.sensors("temp")
    data.update(sample_age_ms=0, dht_valid=False)
    assert "31" not in home.sensors("temp")
    assert "chưa sẵn sàng" in home.sensors("gas")
    home.client.close()
