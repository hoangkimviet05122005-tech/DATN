"""Local WAV loopback for the ESP32, no speech recognition or storage."""
import argparse
import io
import wave
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


class EchoHandler(BaseHTTPRequestHandler):
    def reply(self, body, content_type):
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/api/health":
            self.reply(b'{"ok":true}', "application/json")
        else:
            self.send_error(404)

    def do_POST(self):
        if self.path != "/api/audio":
            return self.send_error(404)
        if self.headers.get_content_type() != "audio/wav":
            return self.send_error(415)
        self.connection.settimeout(10)
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 44 < size <= 384044:
                return self.send_error(413)
            body = self.rfile.read(size)
            with wave.open(io.BytesIO(body), "rb") as wav:
                if wav.getparams()[:3] != (1, 2, 16000):
                    return self.send_error(415)
                frames = wav.getnframes()
                if not frames or len(wav.readframes(frames)) != frames * 2 or len(body) != size:
                    return self.send_error(400)
        except (ValueError, wave.Error, EOFError, TimeoutError):
            return self.send_error(400)
        self.reply(body, "audio/wav")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--bind", default="127.0.0.1")
    args = parser.parse_args()
    ThreadingHTTPServer((args.bind, 8000), EchoHandler).serve_forever()
