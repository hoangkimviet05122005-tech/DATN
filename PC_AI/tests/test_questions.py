import shutil

import httpx
import pytest

import config
from components.ai_engine import Assistant
from components.memory_manage import Memory


@pytest.fixture
def memory(tmp_path):
    shutil.copy(config.ROOT / "data/faq.json", tmp_path)
    return Memory(tmp_path, 10)


def test_faq_variants(memory):
    for question in memory.core:
        match = memory.match_question(f"Em ơi cho anh hỏi {question} vậy?")
        assert match.kind == "answer" and match.question == question
    for text in ("Thủ đô Việt Nam ở đâu?", "Việt Nam có thủ đô là thành phố nào?",
                 "Em có biết thủ đô nước Việt Nam là gì không?", "Thu do Viet Nam la gi"):
        assert "Hà Nội" in memory.find_answer(text)
    assert "Tiểu Trí" in memory.find_answer("Em tên gì?")
    assert memory.match_question("Một giờ có bao nhiêu giây?").kind != "answer"
    assert memory.match_question("Thủ đô của Nhật Bản là gì?").kind == "new"


def test_clarify_and_learn(memory):
    bot = Assistant(config.Config(), memory, None)
    text = "Một ngày có bao nhiêu tiếng?"
    assert "Ý anh là" in bot.respond(text, "a")
    assert "hai mươi bốn" in bot.respond("Đúng rồi", "a")
    assert not memory.list_questions()["new_questions"]
    bot.respond(text, "a")
    assert "dạy em" in bot.respond("Không phải", "a")
    assert memory.list_questions()["new_questions"][0]["question"] == text
    bot.respond("Hai mươi bốn tiếng", "a")
    assert not memory.list_questions()["learned"]
    bot.respond("Xác nhận", "a")
    assert not memory.list_questions()["new_questions"]
    assert bot.respond(text, "a") == "Hai mươi bốn tiếng"


def test_new_queue(memory):
    bot = Assistant(config.Config(), memory, None)
    for _ in range(2):
        assert "dạy em" in bot.respond("Nhà anh nuôi con gì?", "a")
        bot.respond("Hủy", "a")
    queue = memory.list_questions()["new_questions"]
    assert len(queue) == 1 and queue[0]["percent"] < 60
    assert not memory.list_questions()["learned"]
    memory.learn(queue[0]["question"], "Mèo")
    assert memory.find_answer("Em ơi, nhà anh nuôi con gì vậy?") == "Mèo"
    assert memory.list_questions()["learned"][0]["hits"] == 1


def test_close_candidates_do_not_increment_hits(memory):
    memory.learn("Xe của Lan màu gì", "Đỏ")
    memory.learn("Xe của Nam màu gì", "Xanh")
    assert memory.match_question("Xe màu gì").kind == "clarify"
    assert all(row["hits"] == 0 for row in memory.list_questions()["learned"])


def test_claude_header_reloads_without_restart(memory, tmp_path, monkeypatch):
    monkeypatch.setattr(config, "ROOT", tmp_path)
    monkeypatch.setenv("ANTHROPIC_API_KEY", "fallback")
    path = tmp_path / "define_parameter.h"
    keys = []

    def post(url, **kwargs):
        keys.append(kwargs["headers"]["x-api-key"])
        return httpx.Response(200, request=httpx.Request("POST", url),
                              json={"content": [{"text": '{"answer":"OK"}'}]})

    monkeypatch.setattr(httpx, "post", post)
    bot = Assistant(config.Config(), memory, None)
    for key in ("first", "second", ""):
        path.write_text(f'#define AKY_Claude "{key}"', encoding="utf8")
        assert bot.respond("Hỏi Claude kiểm tra", "bot") == "OK"
    assert keys == ["first", "second", "fallback"]
