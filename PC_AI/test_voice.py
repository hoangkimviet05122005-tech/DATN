"""Kiểm tra STT, TTS và HTTP thật trên loopback, dùng Home mô phỏng."""
import io
import json
import shutil
import socket
import tempfile
import threading
import time
import wave
from pathlib import Path

import httpx
import numpy as np
import soxr
import uvicorn

from config import ROOT, Config
from components.audio import Speech, create_wav
from components.home import Home
from main import create_app


class TestSpeech(Speech):
    __test__ = False

    def listen(self, samples):
        self.transcript = super().listen(samples)
        return self.transcript

    def speak(self, text):
        self.answer = text
        return super().speak(text)


def run_test(folder):
    shutil.copy(ROOT / "data/faq.json", folder)
    config = Config(data_dir=folder, home_ip="192.168.1.101", api_key="test", door_key="test-door",
                    admin_key="test-admin-local-123",
                    claude_key="", claude_model="")
    calls = []

    def mock_home(req):
        calls.append((req.url.path, json.loads(req.content)))
        return httpx.Response(200, json={"success": True, "device": req.url.path.split("/")[-1],
                                        "state": json.loads(req.content)["state"]})

    voice = TestSpeech(config)
    home = Home(config, httpx.MockTransport(mock_home))
    app = create_app(config, voice, home)
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
        server = uvicorn.Server(uvicorn.Config(app, proxy_headers=False, log_level="warning"))
        thread = threading.Thread(target=server.run, kwargs={"sockets": [sock]}, daemon=True)
        thread.start()
        try:
            for _ in range(100):
                if server.started:
                    break
                time.sleep(0.05)
            assert server.started
            with httpx.Client(base_url=f"http://127.0.0.1:{port}", trust_env=False, timeout=60) as client:
                print(client.get("/api/health").raise_for_status().json())
                for question, expected in [("Thủ đô của Việt Nam là gì?", "Hà Nội"),
                                           ("Thủ đô Việt Nam ở đâu?", "Hà Nội"),
                                           ("Bật đèn.", "bật đèn"),
                                           ("Bật quạt giúp anh.", "bật quạt"),
                                           ("Tắt quạt đi.", "tắt quạt"),
                                           ("Mở cửa giúp anh.", "đồng ý mở cửa"),
                                           ("Tôi đồng ý mở cửa.", "đã nhận lệnh mở cửa"),
                                           ("Đừng bật quạt.", None)]:
                    if question == "Mở cửa giúp anh.":
                        client.post("/api/door/allow", headers={"X-Admin-Key": config.admin_key},
                                    json={"state": "OPEN"}).raise_for_status()
                    samples = voice.tts.infer(question, voice=config.voice, seed=42)
                    mono = soxr.resample(np.asarray(samples).flatten(), 24000, 16000)
                    body = create_wav(np.pad(mono, (4000, 8000)), 16000)
                    start = time.monotonic()
                    result = client.post("/api/audio", content=body, headers={"Content-Type": "audio/wav"})
                    result.raise_for_status()
                    print(voice.transcript, "->", voice.answer, round(time.monotonic() - start, 2), "s")
                    with wave.open(io.BytesIO(result.content)) as wav:
                        assert wav.getparams()[:3] == (1, 2, 24000)
                        assert wav.getnframes() > 1000 and len(result.content) <= 4194304
                    if expected:
                        assert expected in voice.answer
                assert calls == [("/api/led", {"state": "ON"}), ("/api/fan", {"state": "ON"}),
                                 ("/api/fan", {"state": "OFF"}), ("/api/door", {"state": "OPEN"})]
        finally:
            server.should_exit = True
            thread.join(timeout=10)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        run_test(Path(folder))
