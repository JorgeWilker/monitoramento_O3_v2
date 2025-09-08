import asyncio
import json
import os
import threading
from collections import deque
from typing import Optional

from fastapi import FastAPI, WebSocket, WebSocketDisconnect
from fastapi.middleware.cors import CORSMiddleware
from dotenv import load_dotenv
from paho.mqtt import client as mqtt
from paho.mqtt.client import MQTTMessage

load_dotenv()

MQTT_BROKER_HOST = os.getenv("MQTT_BROKER_HOST", "localhost")
MQTT_BROKER_PORT = int(os.getenv("MQTT_BROKER_PORT", "1883"))
MQTT_TOPIC = os.getenv("MQTT_TOPIC", "sala/sensores/temperatura")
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

# Fila assíncrona para entregar mensagens do MQTT ao WS
mqtt_queue: "asyncio.Queue[dict]" = asyncio.Queue()
# cache dos últimos N eventos (útil para novo cliente pegar histórico rápido)
recent_messages = deque(maxlen=100)

# --- WebSocket manager simples ---
class ConnectionManager:
    def __init__(self):
        self.active: set[WebSocket] = set()

    async def connect(self, websocket: WebSocket):
        await websocket.accept()
        self.active.add(websocket)

    def disconnect(self, websocket: WebSocket):
        self.active.discard(websocket)

    async def broadcast(self, data: dict):
        # Remove sockets desconectados silenciosamente
        to_remove = []
        text = json.dumps(data, ensure_ascii=False)
        for ws in list(self.active):
            try:
                await ws.send_text(text)
            except Exception:
                to_remove.append(ws)
        for ws in to_remove:
            self.disconnect(ws)

manager = ConnectionManager()

# --- MQTT thread (Paho é bloqueante, então rodamos em thread separada) ---
def start_mqtt_loop(loop: asyncio.AbstractEventLoop):
    client = mqtt.Client(
    protocol=mqtt.MQTTv5,  # ou MQTTv311 se o broker não suportar v5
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
            # tenta parsear json; se não for, envia texto cru
            try:
                payload = json.loads(payload_text)
            except json.JSONDecodeError:
                payload = {"value": payload_text}
            event = {
                "topic": msg.topic,
                "payload": payload,
                "qos": msg.qos,
            }
            recent_messages.append(event)
            # empurra para a fila do loop asyncio
            asyncio.run_coroutine_threadsafe(mqtt_queue.put(event), loop)
        except Exception as e:
            print("[MQTT] erro ao processar mensagem:", e)

    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(MQTT_BROKER_HOST, MQTT_BROKER_PORT, keepalive=60)
    client.loop_forever(retry_first_connection=True)

@app.on_event("startup")
async def on_startup():
    loop = asyncio.get_event_loop()
    t = threading.Thread(target=start_mqtt_loop, args=(loop,), daemon=True)
    t.start()
    # tarefa de broadcast: lê da fila e distribui a todos os clientes
    async def fanout():
        while True:
            event = await mqtt_queue.get()
            await manager.broadcast(event)
    asyncio.create_task(fanout())

@app.get("/api/health")
def health():
    return {"status": "ok", "topic": MQTT_TOPIC}

@app.get("/api/last")
def last(n: Optional[int] = 10):
    n = max(1, min(n or 10, len(recent_messages)))
    return list(recent_messages)[-n:]

@app.websocket("/ws")
async def websocket_endpoint(websocket: WebSocket):
    await manager.connect(websocket)
    try:
        # envia um "hello" + histórico curto ao conectar
        await websocket.send_text(json.dumps({"hello": True, "topic": MQTT_TOPIC}))
        snapshot = list(recent_messages)[-10:]
        if snapshot:
            await websocket.send_text(json.dumps({"bootstrap": snapshot}, ensure_ascii=False))
        while True:
            # opcional: receber mensagens do cliente (ex.: ping)
            _ = await websocket.receive_text()
    except WebSocketDisconnect:
        pass
    finally:
        manager.disconnect(websocket)
