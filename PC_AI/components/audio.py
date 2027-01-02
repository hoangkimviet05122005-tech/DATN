import ctypes
import io
import os
import struct
import wave

import numpy as np

MAX_RECORD = 384044
MAX_ANSWER = 4 * 1024 * 1024


def read_wav(body):
    if not 44 < len(body) <= MAX_RECORD or body[:4] != b"RIFF" or body[8:12] != b"WAVE":
        raise ValueError("invalid_wav")
    if int.from_bytes(body[4:8], "little") != len(body) - 8:
        raise ValueError("invalid_size")
    try:
        with wave.open(io.BytesIO(body), "rb") as wav:
            if wav.getparams()[:3] != (1, 2, 16000) or wav.getcomptype() != "NONE":
                raise ValueError("expected_pcm16_mono_16000")
            count = wav.getnframes()
            samples = wav.readframes(count)
            if not 0 < count <= 192000 or len(samples) != count * 2:
                raise ValueError("incomplete_audio")
            if wav.readframes(1):
                raise ValueError("unaligned_pcm")
    except (wave.Error, EOFError, struct.error, RuntimeError) as exc:
        raise ValueError("invalid_wav") from exc
    return np.frombuffer(samples, dtype="<i2").astype(np.float32) / 32768


def create_wav(samples, rate=24000):
    samples = np.asarray(samples, dtype=np.float32).reshape(-1)
    if not samples.size or samples.size * 2 + 44 > MAX_ANSWER or not np.isfinite(samples).all():
        raise ValueError("invalid_tts_audio")
    pcm = (np.clip(samples, -1, 1) * 32767).astype("<i2")
    stream = io.BytesIO()
    with wave.open(stream, "wb") as wav:
        wav.setparams((1, 2, rate, 0, "NONE", ""))
        wav.writeframes(pcm.tobytes())
    return stream.getvalue()


def select_device(device):
    if device != "auto":
        return device
    import ctranslate2
    try:
        if ctranslate2.get_cuda_device_count():
            if os.name == "nt":
                ctypes.WinDLL("cublas64_12.dll")
                ctypes.WinDLL("cudnn64_9.dll")
            return "cuda"
    except (RuntimeError, OSError):
        pass
    return "cpu"


class Speech:
    def __init__(self, config):
        for filename in ("whisper-small/model.bin", "vieneu-nano/vector_estimator.onnx"):
            if not (config.model_dir / filename).is_file():
                raise RuntimeError(f"Thiếu {filename}. Chạy python download_models.py để tải model.")
        from faster_whisper import WhisperModel
        from vieneu import Vieneu

        self.device = select_device(config.device)
        self.voice = config.voice
        self.stt = WhisperModel(str(config.model_dir / "whisper-small"), device=self.device,
                                compute_type="int8_float16" if self.device == "cuda" else "int8",
                                cpu_threads=4, local_files_only=True)
        self.tts = Vieneu(mode="v3nano", onnx_dir=str(config.model_dir / "vieneu-nano"), threads=4)
        if self.voice not in {name for _, name in self.tts.list_preset_voices()}:
            raise ValueError("TTS_VOICE không có trong danh sách giọng VieNeu Nano")

    def listen(self, samples):
        if len(samples) < 3200 or np.max(np.abs(samples)) < 0.003:
            return ""
        segments, _ = self.stt.transcribe(
            samples, language="vi", beam_size=3, condition_on_previous_text=False,
            initial_prompt="Nhà thông minh, quạt, đèn, cửa, cảm biến, nhiệt độ, độ ẩm, khí gas, còi, xác nhận.",
            vad_filter=True, vad_parameters={"min_silence_duration_ms": 450, "min_speech_duration_ms": 150})
        words = []
        for segment in segments:
            # Không bỏ riêng một phần câu vì có thể làm mất từ phủ định.
            if segment.no_speech_prob >= 0.65:
                return ""
            words.append(segment.text.strip())
        return " ".join(words).strip()

    def speak(self, text):
        audio = self.tts.infer(text, voice=self.voice)
        return create_wav(audio, self.tts.sample_rate)
