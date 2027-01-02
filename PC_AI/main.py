import asyncio
import ipaddress
import logging
import secrets
from contextlib import asynccontextmanager
from typing import Literal

from fastapi import FastAPI, HTTPException, Request, Response
from fastapi.concurrency import run_in_threadpool
from pydantic import BaseModel, ConfigDict, Field

from config import Config
from components.audio import MAX_RECORD, Speech, read_wav
from components.memory_manage import Memory
from components.home import Home
from components.home_commands import HOME_COMMANDS
from components.ai_engine import Assistant

log = logging.getLogger("uvicorn.error")


class Lesson(BaseModel):
    model_config = ConfigDict(extra="forbid")
    question: str = Field(min_length=1, max_length=200)
    answer: str = Field(min_length=1, max_length=280)


class DoorPermission(BaseModel):
    state: Literal["OPEN", "CLOSE"]


def create_app(config, speech=None, home=None):
    if config.home_ip:
        ipaddress.IPv4Address(config.home_ip)
    if config.bot_ip:
        ipaddress.IPv4Address(config.bot_ip)
    memory = Memory(config.data_dir, config.capacity)
    home = home or Home(config)
    assistant = Assistant(config, memory, home)
    busy = asyncio.Lock()

    @asynccontextmanager
    async def lifespan(app):
        try:
            app.state.speech = speech or await run_in_threadpool(Speech, config)
            log.info("Speech ready, Whisper %s, VieNeu Nano", app.state.speech.device)
            yield
        finally:
            home.client.close()

    app = FastAPI(title="PC AI", lifespan=lifespan, docs_url=None, redoc_url=None, openapi_url=None)

    def check_admin(req):
        key = req.headers.get("X-Admin-Key", "")
        if (req.client.host not in ("127.0.0.1", "::1") or len(config.admin_key) < 16
                or not secrets.compare_digest(key.encode(), config.admin_key.encode())):
            raise HTTPException(403, "admin_required")

    @app.get("/api/health")
    async def health():
        return {"ok": True, "device": app.state.speech.device, "busy": busy.locked(),
                "home_configured": bool(config.home_ip and config.api_key)}

    @app.get("/api/knowledge")
    def knowledge(req: Request):
        check_admin(req)
        return {**memory.list_questions(), "home_commands": HOME_COMMANDS}

    @app.post("/api/knowledge/learn")
    def learn(req: Request, lesson: Lesson):
        check_admin(req)
        try:
            memory.learn(lesson.question, lesson.answer)
        except ValueError as exc:
            raise HTTPException(400, str(exc)) from exc
        return {"success": True}

    @app.post("/api/door/allow")
    async def allow_door(req: Request, permission: DoorPermission):
        check_admin(req)
        if not config.door_key or not config.api_key or not config.home_ip:
            raise HTTPException(409, "home_not_configured")
        async with busy:
            assistant.allow_door(permission.state)
        return {"state": permission.state, "expires_in": 60}

    def answer_audio(samples, session):
        text = app.state.speech.listen(samples)
        answer = assistant.respond(text, session)
        return app.state.speech.speak(answer)

    @app.post("/api/audio")
    async def audio(req: Request):
        ip = req.client.host
        if ip not in ("127.0.0.1", "::1", config.bot_ip):
            raise HTTPException(403, "unknown_bot")
        if req.headers.get("content-type", "").split(";")[0].strip().lower() != "audio/wav":
            raise HTTPException(415, "expected_audio_wav")
        if busy.locked():
            raise HTTPException(409, "busy")
        body = bytearray()
        try:
            async with asyncio.timeout(5):
                async for chunk in req.stream():
                    if len(body) + len(chunk) > MAX_RECORD:
                        raise HTTPException(413, "record_too_long")
                    body.extend(chunk)
        except TimeoutError as exc:
            raise HTTPException(408, "upload_timeout") from exc
        try:
            samples = read_wav(body)
        except ValueError as exc:
            raise HTTPException(400, str(exc)) from exc
        if busy.locked():
            raise HTTPException(409, "busy")
        async with busy:
            wav = await run_in_threadpool(answer_audio, samples, ip)
        return Response(wav, media_type="audio/wav", headers={"Cache-Control": "no-store"})

    return app


if __name__ == "__main__":
    import uvicorn

    config = Config()
    if config.host != "127.0.0.1" and not config.bot_ip:
        raise SystemExit("Điền BOT_IP trong .env trước khi mở HTTP ra LAN.")
    uvicorn.run(create_app(config), host=config.host, port=8000, proxy_headers=False,
                ws="none", access_log=False)
