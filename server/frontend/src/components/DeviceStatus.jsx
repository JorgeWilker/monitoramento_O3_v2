// DeviceStatus.jsx
import React, { useEffect, useMemo, useState } from "react";

function secondsAgoLabel(ts) {
  if (!ts) return "—";
  const diff = Math.max(0, Math.floor(Date.now() / 1000 - ts));
  if (diff < 60) return `${diff}s`;
  const m = Math.floor(diff / 60);
  if (m < 60) return `${m}m`;
  const h = Math.floor(m / 60);
  return `${h}h`;
}

const METRIC_PATTERNS = [
  /^ppm\d*$/i, /^ppm$/i,
  /^value$/i, /^valor$/i,
  /^celsius$/i, /^temp(erature)?$/i,
  /^humidity$/i,
  /^bytes?$/i,
  /^traf(ego)?$/i,
];

const UNIT_LABEL = {
  celsius: "°C",
  humidity: "%",
  bytes: "B",
  ppm: "ppm",
  value: "",
  valor: "",
};

const isMetricLike = (s) => typeof s === "string" && METRIC_PATTERNS.some(rx => rx.test(s));

function toNumber(x) {
  const n = Number(x);
  return Number.isFinite(n) ? n : null;
}

// extrai número + unidade do msg.value (ou payloads que chegam no value)
function extractValueAndUnit(value) {
  // número direto
  if (typeof value === "number" && Number.isFinite(value)) return { num: value, unit: null };
  // string numérica
  if (typeof value === "string") {
    const n = toNumber(value);
    if (n != null) return { num: n, unit: null };
  }
  // objeto com possíveis chaves
  if (value && typeof value === "object") {
    const candidates = ["value", "ppm", "celsius", "humidity", "bytes", "trafego", "valor"];
    for (const k of candidates) {
      if (k in value) {
        const n = toNumber(value[k]);
        if (n != null) return { num: n, unit: k };
      }
    }
    // fallback: primeiro campo numérico
    for (const [k, v] of Object.entries(value)) {
      const n = toNumber(v);
      if (n != null) return { num: n, unit: k };
    }
  }
  return { num: null, unit: null };
}

// tenta determinar um ID "humano" do emissor
function pickDisplayId(msg) {
  // 1) se msg.id NÃO parecer métrica, use
  if (msg?.id && !isMetricLike(msg.id)) return msg.id;

  // 2) candidatos comuns
  const candidates = [
    msg?.publisher, msg?.device_id, msg?.device, msg?.sender, msg?.sourceId,
  ].filter(Boolean);

  for (const cand of candidates) {
    if (!isMetricLike(cand)) return String(cand);
  }

  // 3) se houver tópico, remova métricas do fim e pegue o segmento anterior
  if (typeof msg?.topic === "string" && msg.topic.length) {
    const parts = msg.topic.split("/").filter(Boolean);
    // remove sufixos métricos (ppm, ppm7, celsius, humidity etc.)
    while (parts.length && isMetricLike(parts[parts.length - 1])) parts.pop();
    // se sobrou algo, use o último segmento como id
    if (parts.length) return parts[parts.length - 1];
  }

  // 4) último recurso: devolve msg.id mesmo que seja métrica
  return msg?.id || "unknown";
}

function formatNumber(num) {
  return Number(num).toFixed(2);
}

/**
 * Props:
 * - msg?: { id?: string, value: any, ts?: number, topic?: string, publisher?: string, device_id?: string, device?: string }
 * - status?: "connected" | "disconnected"
 */
export default function DeviceStatus({ msg, status = "connected" }) {
  // Mapa: displayId -> { id, valueNum, unit, ts }
  const [byId, setById] = useState(() => new Map());

  useEffect(() => {
    if (!msg) return;

    const displayId = pickDisplayId(msg);
    const { num, unit } = extractValueAndUnit(msg.value);

    setById((prev) => {
      const next = new Map(prev);
      const prevEntry = next.get(displayId) || {};
      next.set(displayId, {
        id: displayId,
        valueNum: num,
        unit: unit,
        ts: (typeof msg.ts === "number" ? msg.ts : prevEntry.ts) ?? Math.floor(Date.now() / 1000),
      });
      return next;
    });
  }, [msg]);

  const devices = useMemo(() => {
    // ordena por mais recente
    return Array.from(byId.values()).sort((a, b) => (b.ts || 0) - (a.ts || 0));
  }, [byId]);

  return (
    <div className="bg-white/5 backdrop-blur-xl border border-white/10 rounded-2xl shadow-lg p-6 transition-all duration-300 hover:border-white/20">
      <div className="flex items-center justify-between mb-4">
        <h3 className="text-md font-semibold text-gray-300">Dispositivos</h3>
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

      <div
        className="grid gap-3"
        style={{
          gridTemplateColumns:
            devices.length > 24 ? "repeat(3, minmax(0, 1fr))" :
            devices.length > 12 ? "repeat(2, minmax(0, 1fr))" :
            "repeat(1, minmax(0, 1fr))",
        }}
      >
        {devices.map((d) => {
          const unitPretty = UNIT_LABEL[d.unit] ?? (d.unit || "");
          return (
            <div
              key={d.id}
              className="bg-white/5 border border-white/10 rounded-xl p-4 flex items-center justify-between"
            >
              {/* à esquerda: ID do emissor */}
              <div className="flex flex-col min-w-0">
                <div className="flex items-center gap-2 truncate">
                  <span className="inline-flex h-2 w-2 rounded-full bg-emerald-400"></span>
                  <span className="text-sm font-semibold text-white truncate" title={d.id}>
                    {d.id}
                  </span>
                </div>
                <span className="text-[11px] text-gray-400 mt-1">
                  há {secondsAgoLabel(d.ts)}
                </span>
              </div>

              {/* à direita: valor + unidade */}
              <div className="text-sm text-cyan-300 font-semibold whitespace-nowrap">
                {d.valueNum != null ? formatNumber(d.valueNum) : "—"}
                {unitPretty ? ` ${unitPretty}` : ""}
              </div>
            </div>
          );
        })}

        {devices.length === 0 && (
          <div className="text-sm text-gray-400">Sem dispositivos ainda.</div>
        )}
      </div>
    </div>
  );
}
