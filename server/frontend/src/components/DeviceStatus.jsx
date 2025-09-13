import React, { useEffect, useMemo, useRef, useState } from "react";

/** Config */
const WS_URL = import.meta.env.VITE_WS_URL || "ws://localhost:8000/ws";
const TOPIC_LIST =
  (import.meta.env.VITE_TOPICS && import.meta.env.VITE_TOPICS.split(",").map(s => s.trim()).filter(Boolean)) ||
  ["sala/sensores/#"];

const PER_DEVICE_HISTORY = 3;      // mensagens históricas por device
const MAX_HISTORY_CAP = 600;       // teto de histórico
const MAX_DEVICES_TRACKED = 5000;  // evita crescimento infinito

/** Utils */
function secondsAgo(ts) {
  if (!ts) return "—";
  const diff = Math.max(0, Math.floor(Date.now() / 1000 - ts));
  if (diff < 60) return `${diff}s`;
  const m = Math.floor(diff / 60);
  if (m < 60) return `${m}m`;
  const h = Math.floor(m / 60);
  return `${h}h`;
}
function formatValue(v) {
  if (typeof v === "number" && Number.isFinite(v)) return Number(v).toFixed(2);
  if (typeof v === "object") return JSON.stringify(v);
  return String(v);
}
function summarizePayload(payload, max = 120) {
  let s;
  if (payload == null) s = "—";
  else if (typeof payload === "object") {
    const keys = Object.keys(payload);
    if (keys.length && keys.length <= 3) {
      s = keys.map(k => `${k}=${formatValue(payload[k])}`).join("  ");
    } else if (keys.length) {
      const pick = keys.slice(0, 3).map(k => `${k}=${formatValue(payload[k])}`).join("  ");
      s = `${pick}${keys.length > 3 ? " …" : ""}`;
    } else s = "{}";
  } else s = String(payload);
  return s.length > max ? s.slice(0, max) + "…" : s;
}

export default function DeviceStatus() {
  const [status, setStatus] = useState("connecting");
  const [deviceMap, setDeviceMap] = useState(() => new Map()); // publisher -> { lastSeen, topic, payload }

  // Refs de conexão/estado
  const wsRef = useRef(null);
  const shouldReconnectRef = useRef(true);
  const connectedRef = useRef(false);
  const pingTimerRef = useRef(null);
  const retryTimerRef = useRef(null);
  const lastRequestedRef = useRef(0);
  const eventDedupeRef = useRef(new Set());

  const deviceCount = deviceMap.size;

  const displayLimit = useMemo(() => {
    if (deviceCount <= 6) return 6;
    if (deviceCount <= 12) return 12;
    if (deviceCount <= 24) return 24;
    return 36;
  }, [deviceCount]);

  const desiredHistory = useMemo(() => {
    return Math.min(MAX_HISTORY_CAP, Math.max(30, deviceCount * PER_DEVICE_HISTORY));
  }, [deviceCount]);

  // Insere/atualiza device pelo publisher
  const upsertDevice = (evt) => {
    const { publisher, ts, topic, payload } = evt || {};
    if (!publisher) return; // ignorar msgs sem publisher
    setDeviceMap((prev) => {
      if (prev.size >= MAX_DEVICES_TRACKED && !prev.has(publisher)) return prev;
      const next = new Map(prev);
      const existing = next.get(publisher) || {};
      next.set(publisher, {
        lastSeen: ts || existing.lastSeen || Math.floor(Date.now() / 1000),
        topic: topic || existing.topic,
        payload: payload ?? existing.payload,
      });
      return next;
    });
  };

  // dedupe simples por (topic|ts|payload|publisher)
  const seenKey = (e) => {
    const p = typeof e?.payload === "string" ? e.payload : JSON.stringify(e?.payload ?? {});
    return `${e?.topic}|${e?.ts}|${p}|${e?.publisher ?? ""}`;
  };

  /** Conexão WebSocket (uma vez, tolerante a StrictMode) */
  useEffect(() => {
    const connect = () => {
      if (wsRef.current && [WebSocket.OPEN, WebSocket.CONNECTING].includes(wsRef.current.readyState)) return;

      const ws = new WebSocket(WS_URL);
      wsRef.current = ws;

      ws.onopen = () => {
        connectedRef.current = true;
        setStatus("connected");

        // subscribe + last iniciais
        ws.send(JSON.stringify({
          action: "subscribe",
          topics: TOPIC_LIST,
          select: ["ts", "topic", "publisher", "payload"]
        }));

        const initialN = 50;
        lastRequestedRef.current = initialN;
        ws.send(JSON.stringify({
          action: "last",
          topics: TOPIC_LIST,
          n: initialN,
          select: ["ts", "topic", "publisher", "payload"]
        }));

        // keepalive
        pingTimerRef.current = setInterval(() => {
          try { ws.send(JSON.stringify({ ping: true })); } catch {}
        }, 30000);
      };

      const handleEvent = (ev) => {
        const key = seenKey(ev);
        if (eventDedupeRef.current.has(key)) return;
        eventDedupeRef.current.add(key);
        upsertDevice(ev);
      };

      ws.onmessage = (e) => {
        try {
          const data = JSON.parse(e.data);
          if (Array.isArray(data?.bootstrap)) { data.bootstrap.forEach(handleEvent); return; }
          if (data?.type === "last" && Array.isArray(data.items)) { data.items.forEach(handleEvent); return; }
          if (!data?.hello && !data?.subscribed) handleEvent(data);
        } catch {}
      };

      ws.onerror = () => { try { ws.close(); } catch {} };

      ws.onclose = () => {
        connectedRef.current = false;
        setStatus("disconnected");
        clearInterval(pingTimerRef.current);
        if (shouldReconnectRef.current) {
          retryTimerRef.current = setTimeout(connect, 1000);
        }
      };
    };

    shouldReconnectRef.current = true;
    connect();

    return () => {
      shouldReconnectRef.current = false;
      clearTimeout(retryTimerRef.current);
      clearInterval(pingTimerRef.current);
      try { wsRef.current?.close(); } catch {}
    };
  }, []);

  /** Pede mais histórico quando o nº de devices cresce */
  useEffect(() => {
    const ws = wsRef.current;
    if (!ws || ws.readyState !== WebSocket.OPEN) return;
    if (desiredHistory > lastRequestedRef.current) {
      lastRequestedRef.current = desiredHistory;
      ws.send(JSON.stringify({
        action: "last",
        topics: TOPIC_LIST,
        n: desiredHistory,
        select: ["ts", "topic", "publisher", "payload"]
      }));
    }
  }, [desiredHistory]);

  const publishersToShow = useMemo(() => {
    const arr = Array.from(deviceMap.entries())
      .map(([pub, info]) => ({ publisher: pub, ...info }))
      .sort((a, b) => (b.lastSeen || 0) - (a.lastSeen || 0));
    return arr.slice(0, displayLimit);
  }, [deviceMap, displayLimit]);

  return (
    <div className="bg-white/5 backdrop-blur-xl border border-white/10 rounded-2xl shadow-lg p-6 transition-all duration-300 hover:border-white/20">
      <h3 className="text-md font-semibold text-gray-300 mb-4">Dispositivos Conectados</h3>

      <div className="flex items-center justify-between">
        <div className="flex items-center gap-4">
          <div className="relative flex items-center justify-center w-16 h-16">
            <div className="absolute w-full h-full bg-cyan-500/20 rounded-full animate-pulse"></div>
            <svg xmlns="http://www.w3.org/2000/svg" fill="none" viewBox="0 0 24 24"
                 strokeWidth={1.5} stroke="currentColor" className="w-8 h-8 text-cyan-400">
              <path strokeLinecap="round" strokeLinejoin="round"
                    d="M8.288 15.038a5.25 5.25 0 017.424 0M5.136 12.006a8.25 8.25 0 0113.728 0M1.984 8.974a12 12 0 0119.032 0M12 18.75a.75.75 0 01.75-.75h.008a.75.75 0 01-.75.75v.008a.75.75 0 01-.75.75v-.008z"/>
            </svg>
          </div>
          <span className="text-5xl font-bold text-white tracking-tight">{deviceCount}</span>
        </div>

        <div className="flex items-center gap-2">
          <span className="relative flex h-3 w-3">
            {status === "connected" ? (
              <>
                <span className="animate-ping absolute inline-flex h-full w-full rounded-full bg-green-400 opacity-75"></span>
                <span className="relative inline-flex rounded-full h-3 w-3 bg-green-500"></span>
              </>
            ) : (
              <span className="relative inline-flex rounded-full h-3 w-3 bg-yellow-500"></span>
            )}
          </span>
          <span className={`text-sm ${status === "connected" ? "text-green-400" : "text-yellow-400"}`}>
            {status === "connected" ? "Online" : "Reconectando…"}
          </span>
        </div>
      </div>

      <div className="mt-5 grid gap-3"
           style={{
             gridTemplateColumns:
               deviceCount > 24 ? "repeat(3, minmax(0, 1fr))" :
               deviceCount > 12 ? "repeat(2, minmax(0, 1fr))" :
               "repeat(1, minmax(0, 1fr))"
           }}>
        {publishersToShow.map((d) => (
          <div key={d.publisher} className="bg-white/5 border border-white/10 rounded-xl p-4 flex flex-col gap-2">
            <div className="flex items-center justify-between">
              <div className="flex items-center gap-2 truncate">
                <span className="inline-flex h-2 w-2 rounded-full bg-emerald-400"></span>
                <span className="text-sm font-semibold text-white truncate" title={d.publisher}>{d.publisher}</span>
              </div>
              <span className="text-xs text-gray-400">{secondsAgo(d.lastSeen)} atrás</span>
            </div>

            {d.topic && (
              <div className="text-xs text-cyan-300 truncate" title={d.topic}>{d.topic}</div>
            )}

            <div className="text-sm text-gray-200">
              <span className="text-gray-400 mr-1">Último dado:</span>
              <span className="text-gray-100">{summarizePayload(d.payload)}</span>
            </div>

            <pre className="text-xs text-gray-300 bg-black/30 border border-white/10 rounded-lg p-2 overflow-auto max-h-40">
{JSON.stringify(d.payload ?? {}, null, 2)}
            </pre>
          </div>
        ))}

        {deviceCount > displayLimit && (
          <div className="flex items-center justify-center bg-white/5 border border-white/10 rounded-xl px-3 py-2 text-sm text-gray-300">
            +{deviceCount - displayLimit} mais
          </div>
        )}
      </div>

      <div className="mt-4 text-[11px] text-gray-400">
        Pedindo histórico: <span className="text-gray-300">{desiredHistory}</span> eventos (≈ {PER_DEVICE_HISTORY} por device).
      </div>
    </div>
  );
}
