// LineChart.jsx
import React, { useMemo, useRef, useState } from "react";

/* ------------ utils ------------ */
const clamp = (n, a, b) => Math.max(a, Math.min(b, n));
const normalizeTsToSec = (ts) => (ts > 1e12 ? Math.floor(ts / 1000) : Math.floor(ts));
const fmtTime = (tsSec) => new Date(tsSec * 1000).toLocaleTimeString();

/** cor estável por id (HSL) */
function hashColor(str) {
  let h = 2166136261;
  const s = String(str);
  for (let i = 0; i < s.length; i++) {
    h ^= s.charCodeAt(i);
    h += (h << 1) + (h << 4) + (h << 7) + (h << 8) + (h << 24);
  }
  const hue = (h >>> 0) % 360;
  return `hsl(${hue}, 70%, 55%)`;
}

export default function LineChart({ title = "Monitoramento O3", status = "connected", data = [] }) {
  /* ------------ 1) normalização e janela de 20 pontos ------------ */
  const points = useMemo(() => {
    const norm = (data || [])
      .map((d) => ({
        ts: normalizeTsToSec(d?.ts ?? Date.now() / 1000),
        value: Number(d?.value),
        id: d?.id ?? "unknown",
      }))
      .filter((d) => Number.isFinite(d.value));

    norm.sort((a, b) => a.ts - b.ts);
    return norm.slice(-20);
  }, [data]);

  /* ------------ 2) dimensões e escalas (viewBox fixo) ------------ */
  const W = 520, H = 260;
  const M = { left: 56, right: 14, top: 10, bottom: 24 };
  const innerW = W - M.left - M.right;
  const innerH = H - M.top - M.bottom;

  const [minY, maxY] = useMemo(() => {
    if (points.length === 0) return [0, 1];
    let lo = Infinity, hi = -Infinity;
    for (const p of points) { if (p.value < lo) lo = p.value; if (p.value > hi) hi = p.value; }
    if (lo === hi) { lo -= 0.5; hi += 0.5; }
    const pad = (hi - lo) * 0.12;
    return [lo - pad, hi + pad];
  }, [points]);

  const [minX, maxX] = useMemo(() => {
    if (points.length === 0) {
      const now = Math.floor(Date.now() / 1000);
      return [now - 60, now];
    }
    const a = points[0].ts, b = points[points.length - 1].ts;
    return a === b ? [a - 60, b] : [a, b];
  }, [points]);

  const xScale = (ts) => {
    const t = (ts - minX) / (maxX - minX || 1);
    return M.left + t * innerW;
  };
  const yScale = (v) => {
    const t = (v - minY) / (maxY - minY || 1);
    return M.top + innerH - t * innerH;
  };

  /* ------------ 3) coordenadas e path ------------ */
  const coords = useMemo(
    () => points.map((p) => ({ x: xScale(p.ts), y: yScale(p.value), ...p })),
    [points, minX, maxX, minY, maxY]
  );

  const lineD = useMemo(() => {
    if (!coords.length) return "";
    let d = `M ${coords[0].x} ${coords[0].y}`;
    for (let i = 1; i < coords.length; i++) d += ` L ${coords[i].x} ${coords[i].y}`;
    return d;
  }, [coords]);

  /* ------------ 4) interação (hover com mapeamento pixel → viewBox) ------------ */
  const svgRef = useRef(null);
  const [hover, setHover] = useState(null); // { x, y, p }

  function nearestPoint(mx_view, my_view) {
    let best = null, bestDist = Infinity;
    for (const c of coords) {
      const dx = c.x - mx_view, dy = c.y - my_view;
      const dist = Math.hypot(dx, dy);
      if (dist < bestDist) { bestDist = dist; best = c; }
    }
    // raio de captura (em unidades do viewBox)
    return bestDist <= 20 ? best : null;
  }

  function onMouseMove(e) {
    if (!svgRef.current || coords.length === 0) return;
    const rect = svgRef.current.getBoundingClientRect();
    // converte pixel → viewBox
    const sx = W / rect.width;
    const sy = H / rect.height;
    const mx = (e.clientX - rect.left) * sx;
    const my = (e.clientY - rect.top) * sy;
    const best = nearestPoint(mx, my);
    if (best) setHover({ x: best.x, y: best.y, p: best });
    else setHover(null);
  }
  function onMouseLeave() { setHover(null); }

  function onTouchMove(e) {
    if (!svgRef.current || coords.length === 0) return;
    const touch = e.touches?.[0]; if (!touch) return;
    const rect = svgRef.current.getBoundingClientRect();
    const sx = W / rect.width;
    const sy = H / rect.height;
    const mx = (touch.clientX - rect.left) * sx;
    const my = (touch.clientY - rect.top) * sy;
    const best = nearestPoint(mx, my);
    if (best) setHover({ x: best.x, y: best.y, p: best });
  }
  function onTouchEnd() { setHover(null); }

  /* ------------ 5) eixos ------------ */
  const yTicks = useMemo(() => {
    const out = [];
    const steps = 5;
    for (let i = 0; i <= steps; i++) {
      const v = minY + (i * (maxY - minY)) / steps;
      out.push({ v, y: yScale(v) });
    }
    return out;
  }, [minY, maxY]);

  const xLabels = useMemo(() => {
    if (coords.length <= 1) return [];
    const every = Math.ceil(coords.length / 4); // ~4 labels
    return coords
      .map((c, i) => (i % every === 0 || i === coords.length - 1) ? { x: c.x, label: fmtTime(c.ts) } : null)
      .filter(Boolean);
  }, [coords]);

  const last = coords[coords.length - 1];

  /* ------------ render ------------ */
  return (
    <div className="bg-white/5 backdrop-blur-xl border border-white/10 rounded-2xl shadow-lg p-6 h-full transition-all duration-300 hover:border-white/20">
      <div className="flex items-center mb-2">
        <svg xmlns="http://www.w3.org/2000/svg" className="w-5 h-5 mr-2 text-cyan-400" viewBox="0 0 24 24" fill="currentColor">
          <path fillRule="evenodd" d="M2.25 13.5a8.25 8.25 0 018.25-8.25.75.75 0 01.75.75v6.75H18a.75.75 0 01.75.75 8.25 8.25 0 01-16.5 0z" clipRule="evenodd"/>
          <path fillRule="evenodd" d="M12.75 3a.75.75 0 01.75-.75 8.25 8.25 0 018.25 8.25.75.75 0 01-.75.75h-7.5a.75.75 0 01-.75-.75V3z" clipRule="evenodd"/>
        </svg>
        <h2 className="text-lg font-semibold text-gray-200">{title}</h2>
        <span className="ml-auto text-xs text-gray-400">
          {status === "connected" ? "tempo real" : "reconectando…"} · últimos 20 pontos
        </span>
      </div>

      <div className="w-full h-80 flex items-end justify-center">
        <svg
          ref={svgRef}
          className="w-full h-full"
          viewBox={`0 0 ${W} ${H}`}
          preserveAspectRatio="none"
          onMouseMove={onMouseMove}
          onMouseLeave={onMouseLeave}
          onTouchMove={onTouchMove}
          onTouchEnd={onTouchEnd}
          style={{ cursor: hover ? "pointer" : "default", touchAction: "none" }}
        >
          {/* eixo Y + grid */}
          <line x1={M.left} y1={M.top} x2={M.left} y2={M.top + innerH} stroke="#FFFFFF" strokeWidth="0.6" strokeOpacity="0.15" />
          {yTicks.map((t, i) => (
            <g key={i}>
              <line x1={M.left} y1={t.y} x2={M.left + innerW} y2={t.y} stroke="#FFFFFF" strokeWidth="0.5" strokeOpacity="0.08" />
              <text x={M.left - 6} y={t.y + 3} textAnchor="end" fontSize="10" fill="#94a3b8">
                {Number(t.v).toLocaleString(undefined, { maximumFractionDigits: 2 })}
              </text>
            </g>
          ))}

          {/* linha */}
          {lineD && <path d={lineD} fill="none" stroke="#22d3ee" strokeWidth="2" />}

          {/* pontos (com hit-area maior e cor por id) */}
          {coords.map((c, i) => {
            const stroke = hashColor(c.id);
            const isHover = hover?.p?.ts === c.ts && hover?.p?.id === c.id;
            const r = isHover ? 4.8 : 3.6;
            return (
              <g key={`${c.ts}-${c.id}-${i}`}>
                {/* hit-area: facilita hover/click */}
                <circle
                  cx={c.x}
                  cy={c.y}
                  r={12}
                  fill="transparent"
                  pointerEvents="all"
                  onMouseEnter={() => setHover({ x: c.x, y: c.y, p: c })}
                  onMouseLeave={() => setHover(null)}
                />
                {/* ponto visível */}
                <circle cx={c.x} cy={c.y} r={r} fill="#0b1329" stroke={stroke} strokeWidth="2" />
                {isHover && (
                  <circle cx={c.x} cy={c.y} r={r + 5} fill="none" stroke={stroke} strokeOpacity="0.25" strokeWidth="2" />
                )}
              </g>
            );
          })}

          {/* destaque do último ponto (pulso sutil para sinalizar real-time) */}
          {last && (
            <g>
              <circle cx={last.x} cy={last.y} r="8" fill="none" stroke="#22d3ee" strokeOpacity="0.22" strokeWidth="2">
                <animate attributeName="r" from="6" to="10" dur="1.6s" repeatCount="indefinite" />
                <animate attributeName="stroke-opacity" from="0.35" to="0.0" dur="1.6s" repeatCount="indefinite" />
              </circle>
            </g>
          )}

          {/* crosshair vertical + tooltip com id/valor/hora */}
          {hover && (
            <>
              <line x1={hover.x} y1={M.top} x2={hover.x} y2={M.top + innerH} stroke="#22d3ee" strokeOpacity="0.15" strokeDasharray="4 4" />
              {(() => {
                const pad = 6;
                const lines = [
                  `id: ${hover.p.id}`,
                  `valor: ${hover.p.value}`,
                  `hora: ${fmtTime(hover.p.ts)}`,
                ];
                const boxW = 168, boxH = 54;
                const x = clamp(hover.x + 10, M.left, W - boxW - 4);
                const y = clamp(hover.y - boxH - 8, M.top + 6, H - boxH - 6);
                return (
                  <g>
                    <rect x={x} y={y} width={boxW} height={boxH} rx="8" fill="rgba(8,13,29,0.92)" stroke="#22d3ee" strokeOpacity="0.5" />
                    {lines.map((t, i) => (
                      <text key={i} x={x + pad} y={y + 16 + i * 14} fontSize="11" fill="#cbd5e1">
                        {t}
                      </text>
                    ))}
                  </g>
                );
              })()}
            </>
          )}

          {/* eixo X (algumas labels de tempo) */}
          {xLabels.length > 0 && (
            <g>
              {xLabels.map((t, i) => (
                <text key={i} x={t.x} y={H - 4} textAnchor="middle" fontSize="10" fill="#94a3b8">
                  {t.label}
                </text>
              ))}
            </g>
          )}
        </svg>
      </div>

      <div className="mt-2 text-xs text-gray-400">
        Mostrando {points.length}/20 pontos (descarta os mais antigos conforme chegam novos).
      </div>
    </div>
  );
}
