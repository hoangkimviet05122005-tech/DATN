"""Đối chiếu WAV với chính bộ đọc/ghi C của bo AI khi có GCC."""
import ctypes as c
import os
from pathlib import Path
import shutil
import subprocess
import sys

import numpy as np
import pytest

from config import ROOT
from components.audio import create_wav, read_wav


class WavData(c.Structure):
    _fields_ = [("samples", c.POINTER(c.c_int16)), ("count", c.c_size_t), ("sample_rate", c.c_int)]


def test_wav_firmware(tmp_path):
    folder = ROOT.parent / "FW/AI_Assistant/components/http_audio"
    gcc = shutil.which("gcc")
    if sys.platform == "win32":
        # Dùng GCC native Windows khi MSYS và UCRT cùng có trong PATH.
        folder_bin = Path(ROOT.anchor) / "ucrt64/bin"
        if (folder_bin / "gcc.exe").is_file():
            gcc = str(folder_bin / "gcc.exe")
    if not gcc or not (folder / "wav.c").exists():
        pytest.skip("Cần GCC và mã nguồn FW/AI_Assistant để so sánh")
    lib = tmp_path / ("wav.dll" if sys.platform == "win32" else "wav.so")
    env = dict(os.environ)
    env["PATH"] = os.path.dirname(gcc) + os.pathsep + env["PATH"]
    subprocess.run([gcc, "-shared", "-fPIC", "-I", str(folder / "include"),
                    str(folder / "wav.c"), "-o", str(lib)], check=True, env=env)
    fw = c.CDLL(str(lib))
    fw.read_wav_data.restype = c.c_bool
    record = c.create_string_buffer(44 + 2 * 192000)
    fw.create_wav_header(record, 192000, 16000)
    assert read_wav(record.raw).size == 192000
    answer = create_wav(np.ones(24000) / 2)
    data = WavData()
    assert fw.read_wav_data(answer, len(answer), c.byref(data))
    assert data.count == 24000 and data.sample_rate == 24000 and data.samples[0] == 16383
