import React, { useEffect, useMemo, useRef, useState } from "react";

/** Config */
const WS_URL = import.meta.env.VITE_WS_URL || "ws://localhost:8000/ws";
const TOPICS =
  (import.meta.env.VITE_TOPICS &&
    import.meta.env.VITE_TOPICS.split(",").map((s) => s.trim()).filter(Boolean)) ||
  ["#"];
const MAX_WINDOW_SEC = 8 * 3600;   // 8h
const MIN_WINDOW_SEC = 5 * 60;     // 5min
const VALUE_CANDIDATES = ["value", "trafego", "bytes", "celsius", "valor"];
const RAW_KEEP_SEC = MAX_WINDOW_SEC + 120;

/** Utils */
function nowSec() { return Math.floor(Date.now() / 1000); }
function clamp(n, a, b) { return Math.max(a, Math.min(b, n)); }
function fmtShortDuration(sec) {
  if (sec >= 3600) return `-${Math.round(sec / 3600)}h`;
  if (sec >= 60)   return `-${Math.round(sec / 60)}m`;
  return `-${sec}s`;
}
function pickNumericValue(payload) {
  if (payload == null) return null;
  if (typeof payload === "number" && isFinite(payload)) return payload;
  if (typeof payload === "string") {
    const n = Number(payload);
    if (isFinite(n)) return n;
  }
  if (typeof payload === "object") {
    for (const k of VALUE_CANDIDATES) {
      if (k in payload && isFinite(Number(payload[k]))) return Number(payload[k]);
    }
    for (const v of Object.values(payload)) {
      const n = Number(v);
      if (isFinite(n)) return n;
    }
  }
  return null;
}
/** Ticks “bonitos” 1–2–5 */
function niceStep(rough) {
  const p = Math.floor(Math.log10(rough));
  const base = rough / 10 ** p;
  const niceBase = base <= 1 ? 1 : base <= 2 ? 2 : base <= 5 ? 5 : 10;
  return niceBase * 10 ** p;
}
function niceTicks(min, max, count = 5) {
  if (!isFinite(min) || !isFinite(max) || min === max) return { ticks: [min || 0], step: 1, dec: 0 };
  const span = max - min;
  const step = niceStep(span / count);
  const start = Math.ceil(min / step) * step;
  const stop  = Math.floor(max / step) * step;
  const dec = Math.max(0, -Math.floor(Math.log10(step)));
  const ticks = [];
  for (let v = start; v <= stop + step * 1e-6; v += step) {
    ticks.push(Number(v.toFixed(dec)));
  }
  return { ticks, step, dec };
}
function formatTick(v, dec) {
  return Number(v.toFixed(dec)).toLocaleString(undefined, { minimumFractionDigits: 0, maximumFractionDigits: dec });
}
/** bucket size: fino <1h; 1h para médias horárias */
function pickBucketSize(windowSec) {
  if (windowSec < 3600) {
    const targetPoints = 120;
    const raw = Math.floor(windowSec / targetPoints);
    return clamp(raw, 5, 30); // 5–30s
  }
  return 3600; // 1h
}
/** agrega em {t, avg} */
function aggregate(rawEvents, windowStart, windowEnd, bucketSize) {
  const buckets = new Map();
  for (const e of rawEvents) {
    const ts = Math.floor(e.ts || nowSec());
    if (ts < windowStart || ts > windowEnd) continue;
    const v = pickNumericValue(e.payload);
    if (!isFinite(v)) continue;
    const start = Math.floor(ts / bucketSize) * bucketSize;
    const b = buckets.get(start) || { sum: 0, count: 0 };
    b.sum += v; b.count += 1;
    buckets.set(start, b);
  }
  const points = [];
  for (let t = Math.floor(windowStart / bucketSize) * bucketSize; t <= windowEnd; t += bucketSize) {
    const b = buckets.get(t);
    const avg = b ? b.sum / b.count : null;
    points.push({ t, avg });
  }
  return points;
}

const ChartIcon = () => (
  <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"
       fill="currentColor" className="w-5 h-5 mr-2 text-cyan-400">
    <path fillRule="evenodd"
          d="M2.25 13.5a8.25 8.25 0 018.25-8.25.75.75 0 01.75.75v6.75H18a.75.75 0 01.75.75 8.25 8.25 0 01-16.5 0z"
          clipRule="evenodd"/>
    <path fillRule="evenodd"
          d="M12.75 3a.75.75 0 01.75-.75 8.25 8.25 0 018.25 8.25.75.75 0 01-.75.75h-7.5a.75.75 0 01-.75-.75V3z"
          clipRule="evenodd"/>
  </svg>
);

export default function LineChart() {
  const [status, setStatus] = useState("connecting");
  const [firstTs, setFirstTs] = useState(null);
  const [lastValue, setLastValue] = useState(null);
  const [lastTs, setLastTs] = useState(null);

  // dados brutos
  const rawRef = useRef([]); // {ts, payload}

  // Refs de conexão
  const wsRef = useRef(null);
  const shouldReconnectRef = useRef(true);
  const connectedRef = useRef(false);
  const pingTimerRef = useRef(null);
  const retryTimerRef = useRef(null);
  const lastAskNRef = useRef(0);

  /** Conexão WS (uma vez) */
  useEffect(() => {
    const connect = () => {
      if (wsRef.current && [WebSocket.OPEN, WebSocket.CONNECTING].includes(wsRef.current.readyState)) return;

      const ws = new WebSocket(WS_URL);
      wsRef.current = ws;

      ws.onopen = () => {
        connectedRef.current = true;
        setStatus("connected");

        ws.send(JSON.stringify({ action: "subscribe", topics: TOPICS, select: ["ts", "payload"] }));

        const n = 400; // ~5min
        lastAskNRef.current = n;
        ws.send(JSON.stringify({ action: "last", topics: TOPICS, n, select: ["ts", "payload"] }));

        pingTimerRef.current = setInterval(() => {
          try { ws.send(JSON.stringify({ ping: true })); } catch {}
        }, 30000);
      };

      const ingest = (ev) => {
        const ts = Math.floor(ev.ts || nowSec());
        const v  = pickNumericValue(ev.payload);
        if (Number.isFinite(v)) { setLastValue(v); setLastTs(ts); }
        rawRef.current.push({ ts, payload: ev.payload });

        const minTs = nowSec() - RAW_KEEP_SEC;
        if (rawRef.current.length > 50000 || rawRef.current[0]?.ts < minTs) {
          rawRef.current = rawRef.current.filter(r => r.ts >= minTs);
        }
        setFirstTs(cur => cur ?? ts);
      };

      ws.onmessage = (e) => {
        try {
          const data = JSON.parse(e.data);
          if (Array.isArray(data?.bootstrap)) { data.bootstrap.forEach(ingest); return; }
          if (data?.type === "last" && Array.isArray(data.items)) { data.items.forEach(ingest); return; }
          if (!data?.hello && !data?.subscribed) ingest(data);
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

  /** Janela de tempo dinâmica: 5min → 8h */
  const windowSec = useMemo(() => {
    const start = firstTs ?? nowSec();
    const elapsed = Math.max(0, nowSec() - start);
    return clamp(elapsed, MIN_WINDOW_SEC, MAX_WINDOW_SEC);
  }, [firstTs, lastTs]);

  /** Pede mais histórico conforme a janela cresce */
  useEffect(() => {
    const ws = wsRef.current;
    if (!ws || ws.readyState !== WebSocket.OPEN) return;
    const desired = clamp(Math.floor(windowSec * 2), 400, 5000); // ~2 amostras/s
    if (desired > lastAskNRef.current) {
      lastAskNRef.current = desired;
      ws.send(JSON.stringify({ action: "last", topics: TOPICS, n: desired, select: ["ts", "payload"] }));
    }
  }, [windowSec]);

  /** Agregação para desenhar */
  const { points, yMin, yMax } = useMemo(() => {
    const end = nowSec();
    const start = end - windowSec;
    const b = pickBucketSize(windowSec);
    const pts = aggregate(rawRef.current, start, end, b);

    let min = Infinity, max = -Infinity;
    for (const p of pts) {
      if (p.avg == null) continue;
      if (p.avg < min) min = p.avg;
      if (p.avg > max) max = p.avg;
    }
    if (!isFinite(min)) min = 0;
    if (!isFinite(max)) max = 1;
    if (min === max) { min -= 0.5; max += 0.5; }
    const pad = (max - min) * 0.1;
    return { points: pts, yMin: min - pad, yMax: max + pad };
  }, [windowSec, lastTs]);

  /** Escalas e dimensões */
  const W = 400, H = 200;
  const M = { left: 54, right: 8, top: 8, bottom: 18 };
  const innerW = W - M.left - M.right;
  const innerH = H - M.top - M.bottom;

  const xScale = (t) => {
    const end = nowSec();
    const start = end - windowSec;
    return M.left + ((t - start) / windowSec) * innerW;
  };
  const yScale = (v) => M.top + innerH - ((v - yMin) / (yMax - yMin)) * innerH;

  /** Ticks Y dinâmicos */
  const yTicksObj = useMemo(() => niceTicks(yMin, yMax, 5), [yMin, yMax]);
  const yTicks = yTicksObj.ticks;

  /** Paths */
  const { lineD, areaD, dots } = useMemo(() => {
    const coords = [];
    let lastY = null;
    for (const p of points) {
      const x = xScale(p.t);
      const y = p.avg == null ? (lastY ?? yScale(yMin)) : (lastY = yScale(p.avg));
      coords.push([x, y, p.avg]);
    }
    if (!coords.length) return { lineD: "", areaD: "", dots: [] };
    let d = `M ${coords[0][0]} ${coords[0][1]}`;
    for (let i = 1; i < coords.length; i++) d += ` L ${coords[i][0]} ${coords[i][1]}`;
    const area = `${d} L ${coords[coords.length - 1][0]} ${M.top + innerH} L ${coords[0][0]} ${M.top + innerH} Z`;
    const pts = coords.filter(c => c[2] != null).slice(-8).map(([x,y],i)=>({x,y,key:i}));
    return { lineD: d, areaD: area, dots: pts };
  }, [points, yMin, yMax]);

  /** Ticks X (legendas) */
  const xTicks = useMemo(() => {
    const end = nowSec();
    return [1,2,3,4].map((i) => {
      const t = end - (windowSec * (4 - i)) / 4;
      return { x: xScale(t), label: i === 4 ? "Agora" : fmtShortDuration(end - t) };
    });
  }, [windowSec, lastTs]);

  return (
    <div className="bg-white/5 backdrop-blur-xl border border-white/10 rounded-2xl shadow-lg p-6 h-full transition-all duration-300 hover:border-white/20">
      <div className="flex items-center mb-2">
        <ChartIcon />
        <h2 className="text-lg font-semibold text-gray-200">Monitoramento O3</h2>
        <span className="ml-auto text-xs text-gray-400">
          {status === "connected" ? "tempo real" : "reconectando…"} · janela{" "}
          {windowSec >= 3600 ? `${Math.round(windowSec/3600)}h` : `${Math.round(windowSec/60)}min`}
          {windowSec >= 3600 ? " (média/h)" : ""}
        </span>
      </div>

      <div className="mb-2 text-sm text-gray-300">
        Último:{" "}
        <span className="text-cyan-300 font-semibold">
          {lastValue != null ? Number(lastValue).toFixed(2) : "—"}
        </span>{" "}
        {lastTs ? <span className="text-gray-500">({new Date(lastTs * 1000).toLocaleTimeString()})</span> : null}
      </div>

      <div className="w-full h-80 flex items-end justify-center">
        <svg className="w-full h-full" viewBox={`0 0 ${W} ${H}`} preserveAspectRatio="none">
          <defs>
            <linearGradient id="chartGradient" x1="0" y1="0" x2="0" y2="1">
              <stop offset="0%" stopColor="#22d3ee" stopOpacity="0.35" />
              <stop offset="100%" stopColor="#083344" stopOpacity="0.08" />
            </linearGradient>
          </defs>

          {/* eixo Y e grid */}
          <line x1={M.left} y1={M.top} x2={M.left} y2={M.top + innerH}
                stroke="#FFFFFF" strokeWidth="0.6" strokeOpacity="0.15" />
          {yTicks.map((tv, i) => {
            const y = yScale(tv);
            return (
              <g key={i}>
                <line x1={M.left} y1={y} x2={M.left + innerW} y2={y}
                      stroke="#FFFFFF" strokeWidth="0.5" strokeOpacity="0.08" />
                <text x={M.left - 6} y={y + 3} textAnchor="end"
                      fontSize="10" fill="#94a3b8">
                  {formatTick(tv, yTicksObj.dec)}
                </text>
              </g>
            );
          })}

          {/* Área e linha */}
          {areaD && <path d={areaD} fill="url(#chartGradient)" stroke="none" />}
          {lineD && <path d={lineD} fill="none" stroke="#22d3ee" strokeWidth="2" />}

          {/* Pontos */}
          {dots.map((pt) => (
            <circle key={pt.key} cx={pt.x} cy={pt.y} r="3"
                    fill="#0b1329" stroke="#22d3ee" strokeWidth="2" />
          ))}
        </svg>
      </div>

      {/* Eixo X (legendas) */}
      <div className="flex justify-between text-xs text-gray-400 mt-2 px-1">
        {xTicks.map((t, i) => (
          <span key={i} style={{ transform: "translateX(-10%)" }}>{t.label}</span>
        ))}
      </div>
    </div>
  );
}
