import json
import re
import sqlite3
import unicodedata
from collections import Counter
from contextlib import closing
from dataclasses import dataclass
from difflib import SequenceMatcher

from config import MATCH_PERCENT, NEW_QUESTION_PERCENT, MIN_GAP_PERCENT


def normalize_text(text):
    text = unicodedata.normalize("NFC", text.casefold())
    return " ".join(re.findall(r"[^\W_]+", text))


def remove_accent(text):
    text = unicodedata.normalize("NFD", text.replace("đ", "d"))
    return "".join(c for c in text if not unicodedata.combining(c))


def question_words(text):
    # Giữ riêng danh từ "cửa" khi lược bỏ từ nối "của".
    text = remove_accent(re.sub(r"\bcửa\b", "door", normalize_text(text)))
    text = re.sub(r"^(?:(?:em oi|tieu tri oi|lam on|cho (?:anh|toi|minh) hoi|"
                  r"(?:anh|toi|minh) muon biet|em cho anh biet|cho anh biet) )+", "", text)
    text = re.sub(r"(?: (?:vay|nhi|nhe|a|the|ha|giup anh|duoc khong))+$", "", text)
    text = re.sub(r"^(?:em|ban) co biet (.+) khong$", r"\1", text)
    text = re.sub(r"\b(?:hien nay|bay gio)\b", "", text)
    text = " ".join(text.split())
    text = re.sub(r"^(?:em|ban) ten (?:la )?gi$", "ten em", text)
    text = re.sub(r"^(?:em|ban) co the lam (?:duoc )?gi$", "em lam duoc gi", text)
    text = re.sub(r"\b(?:la gi|la dau|la noi nao|la thanh pho (?:nao|gi)|o dau|ten gi)\b$", "", text)
    text = re.sub(r"\b(?:co bao nhieu|co may|gom bao nhieu)\b", "bao nhieu", text)
    text = re.sub(r"\b(?:ten cua em|em ten|ban ten)\b", "ten em", text)
    text = re.sub(r"\bnuoc viet nam\b", "viet nam", text)
    text = re.sub(r"\bco thu do\b", "thu do", text)
    text = re.sub(r"\b(?:la|cua)\b", " ", text)
    return text.split() or remove_accent(normalize_text(text)).split()


def similarity_percent(left, right):
    if left == right:
        return 100
    common = sum((Counter(left) & Counter(right)).values())
    overlap = 2 * common / (len(left) + len(right))
    letters = SequenceMatcher(None, " ".join(left), " ".join(right), autojunk=False).ratio()
    score = round(100 * (0.6 * overlap + 0.4 * letters))
    if overlap == 1:
        score = max(score, 90)
    # Khác số, phủ định hoặc đổi từ quan trọng thì hỏi lại trước khi trả lời.
    changed = set(left) ^ set(right)
    if (changed & {"khong", "chua", "nhat", "nhieu", "it", "lon", "nho", "cao", "thap",
                   "bat", "tat", "mo", "dong", "mot", "hai", "ba", "bon", "nam", "sau", "bay", "tam", "chin"}
            or any(word.isdigit() for word in changed)
            or (common < min(len(left), len(right)) and letters < 0.94)):
        score = min(score, MATCH_PERCENT - 1)
    return score


@dataclass(frozen=True)
class QuestionMatch:
    kind: str
    percent: int
    question: str


class Memory:
    def __init__(self, data_dir, capacity):
        if capacity < 1:
            raise ValueError("LEARNED_LIMIT phải lớn hơn 0")
        self.path = data_dir / "assistant.db"
        self.capacity = capacity
        self.core = json.loads((data_dir / "faq.json").read_text(encoding="utf8"))
        self.questions = {normalize_text(q): a for q, a in self.core.items()}
        self.original = {normalize_text(q): q for q in self.core}
        if len(self.questions) != len(self.core):
            raise ValueError("Trùng câu hỏi trong faq.json")
        with closing(sqlite3.connect(self.path)) as db, db:
            db.execute("""CREATE TABLE IF NOT EXISTS learned_faq (
                id INTEGER PRIMARY KEY, norm TEXT UNIQUE, question TEXT, answer TEXT,
                hits INTEGER DEFAULT 0, last_used INTEGER DEFAULT 0)""")
            db.execute("""CREATE TABLE IF NOT EXISTS new_questions (
                norm TEXT PRIMARY KEY, question TEXT, percent INTEGER)""")

    def add_new_question(self, question, percent):
        norm = normalize_text(question)
        if not norm or norm in self.questions:
            return
        with closing(sqlite3.connect(self.path)) as db, db:
            db.execute("""INSERT OR REPLACE INTO new_questions
                          SELECT ?, ?, ? WHERE NOT EXISTS
                          (SELECT 1 FROM learned_faq WHERE norm=?)""", (norm, question, percent, norm))
            db.execute("""DELETE FROM new_questions WHERE rowid IN
                          (SELECT rowid FROM new_questions ORDER BY rowid DESC LIMIT -1 OFFSET ?)""",
                       (self.capacity,))

    def list_questions(self):
        with closing(sqlite3.connect(self.path)) as db:
            db.row_factory = sqlite3.Row
            rows = db.execute("SELECT question, answer, hits FROM learned_faq ORDER BY id")
            new = db.execute("SELECT question, percent FROM new_questions ORDER BY rowid DESC")
            return {"core": self.core, "learned": [dict(row) for row in rows], "limit": self.capacity,
                    "new_questions": [dict(row) for row in new]}

    def learn(self, question, answer):
        norm = normalize_text(question)
        if not norm or not normalize_text(answer) or len(question) > 200 or len(answer) > 280:
            raise ValueError("Câu hỏi hoặc câu trả lời không hợp lệ")
        if norm in self.questions:
            raise ValueError("Không ghi đè câu hỏi gốc")
        with closing(sqlite3.connect(self.path)) as db, db:
            db.execute("""INSERT INTO learned_faq(norm, question, answer, last_used)
                          VALUES(?, ?, ?, unixepoch())
                          ON CONFLICT(norm) DO UPDATE SET answer=excluded.answer, last_used=unixepoch()""",
                       (norm, question.strip(), answer.strip()))
            db.execute("DELETE FROM new_questions WHERE norm=?", (norm,))
            # Chỉ loại các câu học cũ, ít hỏi nhất trước, cùng số lượt thì loại câu lâu dùng.
            db.execute("""DELETE FROM learned_faq WHERE id IN (
                          SELECT id FROM learned_faq WHERE norm != ?
                          ORDER BY hits DESC, last_used DESC, id DESC LIMIT -1 OFFSET ?)""",
                       (norm, self.capacity - 1))

    def match_question(self, text):
        norm = normalize_text(text)
        with closing(sqlite3.connect(self.path)) as db:
            questions = dict(db.execute("SELECT norm, question FROM learned_faq"))
        questions.update(self.original)
        if norm in questions:
            return QuestionMatch("answer", 100, questions[norm])
        query = question_words(norm)
        scores = sorted(((similarity_percent(query, question_words(key)), question)
                         for key, question in questions.items()), reverse=True)
        if not scores or scores[0][0] < NEW_QUESTION_PERCENT:
            return QuestionMatch("new", scores[0][0] if scores else 0, "")
        percent, question = scores[0]
        close = len(scores) > 1 and percent - scores[1][0] < MIN_GAP_PERCENT
        kind = "answer" if percent >= MATCH_PERCENT and not close else "clarify"
        return QuestionMatch(kind, percent, question)

    def get_answer(self, question):
        norm = normalize_text(question)
        if norm in self.questions:
            return self.questions[norm]
        with closing(sqlite3.connect(self.path)) as db, db:
            row = db.execute("""UPDATE learned_faq SET hits=hits+1, last_used=unixepoch()
                                WHERE norm=? RETURNING answer""", (norm,)).fetchone()
            return row[0] if row else None

    def find_answer(self, text):
        match = self.match_question(text)
        return self.get_answer(match.question) if match.kind == "answer" else None
