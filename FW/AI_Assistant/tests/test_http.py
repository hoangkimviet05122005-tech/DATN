import http.client
import io
import threading
import wave
from echo_server import EchoHandler, ThreadingHTTPServer


def run_test():
    with ThreadingHTTPServer(("127.0.0.1", 0), EchoHandler) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            client = http.client.HTTPConnection(*server.server_address, timeout=3)
            client.request("GET", "/api/health")
            response = client.getresponse()
            assert response.status == 200 and response.read() == b'{"ok":true}'
            data = io.BytesIO()
            with wave.open(data, "wb") as wav:
                wav.setparams((1, 2, 16000, 0, "NONE", ""))
                wav.writeframes(bytes(384000))
            for body, status in [(data.getvalue(), 200), (bytes(100), 400), (b"", 413)]:
                client.request("POST", "/api/audio", body, {"Content-Type": "audio/wav", "Content-Length": str(len(body) or 384045)})
                response = client.getresponse()
                assert response.status == status
                result = response.read()
                if status == 200:
                    assert result == body
            client.close()
        finally:
            server.shutdown()
            thread.join()
    print("HTTP OK")


if __name__ == "__main__":
    run_test()

