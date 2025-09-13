import asyncio
import json
import os
import re
import threading
import time
from collections import deque
from typing import Any, Dict, List, Optional
from urllib.parse import unquote

from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware
from dotenv import load_dotenv
from paho.mqtt import client as mqtt
from paho.mqtt.client import MQTTMessage

load_dotenv()

MQTT_BROKER_HOST = os.getenv("MQTT_BROKER_HOST", "127.0.0.1")
MQTT_BROKER_PORT = int(os.getenv("MQTT_BROKER_PORT", "1883"))
# Dica: para “ler tudo”, defina MQTT_TOPIC=# no seu .env
MQTT_TOPIC = os.getenv("MQTT_TOPIC", "#")
MQTT_USERNAME = os.getenv("MQTT_USERNAME")
MQTT_PASSWORD = os.getenv("MQTT_PASSWORD")

app = FastAPI(title="MQTT → WebSocket bridge")

# CORS para o frontend
app.add_middleware(
    CORSMiddleware,
    allow_origins=["*"],  # em prod restrinja para o domínio do frontend
    allow_credentials=True,
    allow_methods=["*"],
    allow_headers=["*"],
)

# -------- Infra interna --------
mqtt_queue: "asyncio.Queue[dict]" = asyncio.Queue()
recent_messages = deque(maxlen=500)  # histórico maior

def mqtt_pattern_to_regex(pattern: str) -> re.Pattern:
    """Converte +/# em regex para filtrar tópicos localmente."""
    esc = re.escape(pattern)
    esc = esc.replace(r'\+', r'[^/]+').replace(r'\#', r'.*')
    return re.compile(r'^' + esc + r'$')

def dot_get(d: Dict[str, Any], path: str) -> Any:
    cur = d
    for part in path.split("."):
        if isinstance(cur, dict) and part in cur:
            cur = cur[part]
        else:
            return None
    return cur

def select_fields(event: Dict[str, Any], select: Optional[List[str]]) -> Dict[str, Any]:
    """Mantém apenas os campos desejados; suporta 'payload.x.y'."""
    if not select:
        return event
    out: Dict[str, Any] = {}
    for key in select:
        if key in event:
            out[key] = event[key]
        else:
            val = dot_get(event, key)
            if val is not None:
                parts = key.split(".")
                cur = out
                for p in parts[:-1]:
                    cur = cur.setdefault(p, {})
                cur[parts[-1]] = val
    return out

def get_user_property(msg: MQTTMessage, key: str) -> Optional[str]:
    """Lê User Property (MQTT v5)."""
    try:
        up = getattr(msg.properties, "UserProperty", None)
        if not up:
            return None
        # lista de (k, v)
        for k, v in up:
            if k == key:
                return v
    except Exception:
        pass
    return None

# -------- WebSocket Manager (com filtros) --------
class ConnectionManager:
    def __init__(self):
        # ws -> {"patterns": [regex], "select": [str] | None}
        self.active: Dict[WebSocket, Dict[str, Any]] = {}

    def connect(self, websocket: WebSocket, patterns: List[str], select: Optional[List[str]]):
        compiled = [mqtt_pattern_to_regex(p) for p in (patterns or ["#"])]
        self.active[websocket] = {"patterns": compiled, "select": select}

    def update(self, websocket: WebSocket, patterns: Optional[List[str]] = None,
               select: Optional[List[str]] = None):
        meta = self.active.get(websocket)
        if not meta:
            return
        if patterns is not None:
            meta["patterns"] = [mqtt_pattern_to_regex(p) for p in (patterns or ["#"])]
        if select is not None:
            meta["select"] = select

    def disconnect(self, websocket: WebSocket):
        self.active.pop(websocket, None)

    async def broadcast_filtered(self, event: Dict[str, Any]):
        topic = event.get("topic", "")
        text_cache: Dict[int, str] = {}
        to_remove: List[WebSocket] = []
        for ws, meta in list(self.active.items()):
            try:
                pats = meta["patterns"]
                sel  = meta.get("select")
                if any(rx.match(topic) for rx in pats):
                    # cacheia serialização por assinatura (id(sel)) para economizar
                    key = id(sel) if sel is not None else -1
                    if key not in text_cache:
                        data = select_fields(event, sel)
                        text_cache[key] = json.dumps(data, ensure_ascii=False)
                    await ws.send_text(text_cache[key])
            except Exception:
                to_remove.append(ws)
        for ws in to_remove:
            self.disconnect(ws)

manager = ConnectionManager()

# -------- MQTT thread (bloqueante) --------
def start_mqtt_loop(loop: asyncio.AbstractEventLoop):
    client = mqtt.Client(
        protocol=mqtt.MQTTv5,  # use MQTTv311 se seu broker não suportar v5
        callback_api_version=mqtt.CallbackAPIVersion.VERSION2
    )

    if MQTT_USERNAME:
        client.username_pw_set(MQTT_USERNAME, MQTT_PASSWORD or None)

    def on_connect(c, userdata, flags, reason_code, properties=None):
        print(f"[MQTT] conectado: {reason_code}, assinando {MQTT_TOPIC}")
        c.subscribe(MQTT_TOPIC, qos=1)

    def on_message(c, userdata, msg: MQTTMessage):
        try:
            payload_text = msg.payload.decode("utf-8", errors="replace")
            try:
                payload = json.loads(payload_text)
            except json.JSONDecodeError:
                payload = {"value": payload_text}

            # detecta publisher
            publisher = (
                (payload.get("publisher") if isinstance(payload, dict) else None)
                or get_user_property(msg, "publisher")
                or None
            )

            event = {
                "ts": time.time(),
                "topic": msg.topic,
                "qos": msg.qos,
                "publisher": publisher,
                "payload": payload,
            }
            recent_messages.append(event)
            asyncio.run_coroutine_threadsafe(mqtt_queue.put(event), loop)
        except Exception as e:
            print("[MQTT] erro ao processar mensagem:", e)

    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(MQTT_BROKER_HOST, MQTT_BROKER_PORT, keepalive=60)
    client.loop_forever(retry_first_connection=True)

# -------- Lifecycle --------
@app.on_event("startup")
async def on_startup():
    loop = asyncio.get_event_loop()
    threading.Thread(target=start_mqtt_loop, args=(loop,), daemon=True).start()

    async def fanout():
        while True:
            event = await mqtt_queue.get()
            await manager.broadcast_filtered(event)
    asyncio.create_task(fanout())

# -------- HTTP --------
@app.get("/api/health")
def health():
    return {"status": "ok", "topic": MQTT_TOPIC}

@app.get("/api/last")
def api_last(n: Optional[int] = 20, topics: str = "#"):
    """Últimos N eventos, com filtro por tópicos (CSV com curingas MQTT)."""
    pats = [mqtt_pattern_to_regex(p.strip()) for p in topics.split(",") if p.strip()]
    items = [e for e in list(recent_messages)[-500:] if any(rx.match(e["topic"]) for rx in pats)]
    n = max(1, min(n or 20, len(items)))
    return items[-n:]

# -------- WebSocket dinâmico --------
@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket):
    await websocket.accept()

    # defaults iniciais por query (?topics=a/#,b/#)
    raw = websocket.query_params.get("topics")
    topics = [unquote(p).strip() for p in raw.split(",")] if raw else ["#"]
    select: Optional[List[str]] = None

    manager.connect(websocket, topics, select)
    try:
        await websocket.send_text(json.dumps({"hello": True, "topics": topics, "select": select}))

        # bootstrap inicial filtrado
        pats = [mqtt_pattern_to_regex(p) for p in topics]
        snapshot = [e for e in list(recent_messages)[-100:] if any(rx.match(e["topic"]) for rx in pats)]
        if snapshot:
            boot = [select_fields(e, select) for e in snapshot]
            await websocket.send_text(json.dumps({"bootstrap": boot}, ensure_ascii=False))

        # comandos do cliente
        while True:
            raw_msg = await websocket.receive_text()
            try:
                msg = json.loads(raw_msg)
            except Exception:
                continue

            action = msg.get("action")

            if action == "subscribe":
                # { action:"subscribe", topics:["sala/#","logs/#"], select:["ts","topic","publisher","payload.celsius"] }
                new_topics = msg.get("topics") or ["#"]
                new_select = msg.get("select") or None
                manager.update(websocket, patterns=new_topics, select=new_select)
                await websocket.send_text(json.dumps({"subscribed": new_topics, "select": new_select}))

                # bootstrap do novo conjunto
                pats = [mqtt_pattern_to_regex(p.strip()) for p in new_topics]
                snap = [e for e in list(recent_messages)[-100:] if any(rx.match(e["topic"]) for rx in pats)]
                if snap:
                    snap = [select_fields(e, new_select) for e in snap]
                    await websocket.send_text(json.dumps({"bootstrap": snap}, ensure_ascii=False))

            elif action == "last":
                # { action:"last", topics:["sala/#"], n:50, select:["ts","payload"] }
                req_topics = msg.get("topics") or ["#"]
                n = int(msg.get("n", 20))
                sel = msg.get("select") or select
                pats = [mqtt_pattern_to_regex(p.strip()) for p in req_topics]
                items = [e for e in list(recent_messages)[-500:] if any(rx.match(e["topic"]) for rx in pats)]
                items = items[-n:]
                items = [select_fields(e, sel) for e in items]
                await websocket.send_text(json.dumps({"type": "last", "items": items}, ensure_ascii=False))

            else:
                # ignore pings/outros
                pass

    except WebSocketDisconnect:
        pass
    finally:
        manager.disconnect(websocket)
