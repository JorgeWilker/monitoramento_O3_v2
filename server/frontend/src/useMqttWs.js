import { useEffect, useRef, useState } from "react";
import { getSocket, releaseSocket } from "./wsClient";

// Fallback seguro para quem não setou VITE_WS_URL
function defaultWsUrl() {
  const isHttps = typeof location !== "undefined" && location.protocol === "https:";
  const scheme = isHttps ? "wss" : "ws";
  //  aponte direto para o backend em :8000 
  const host = (import.meta?.env?.VITE_WS_HOST) || "127.0.0.1:8000";
  // "%23" = "#"
  return (import.meta?.env?.VITE_WS_URL) || `${scheme}://${host}/ws?topics=%23`;
}

/**
 * useMqttWs(url?)
 * - Abre uma única conexão por URL (singleton por URL)
 * - Reabre quando a URL muda
 * - Reconecta com backoff exponencial (até 30s)
 * - Expõe { status, onEvent, send, subscribe, requestLast }
 */
export function useMqttWs(url) {
  const [status, setStatus] = useState("connecting"); // "connecting" | "open" | "closed"
  const socketRef = useRef(null);
  const urlRef = useRef(url || defaultWsUrl());
  const handlerRef = useRef(null);
  const retryRef = useRef(0);
  const timersRef = useRef({ ping: null, retry: null });

  // Se o chamador trocar a URL, feche a atual e force nova conexão
  useEffect(() => {
    const nextUrl = url || defaultWsUrl();
    if (nextUrl !== urlRef.current) {
      try { socketRef.current?.close(1000, "url changed"); } catch {}
      releaseSocket(urlRef.current);
      socketRef.current = null;
      urlRef.current = nextUrl;
      setStatus("connecting");
      retryRef.current = 0;
    }
  }, [url]);

  // Conectar (evita duplo-connect em StrictMode via sentinela socketRef.current)
  useEffect(() => {
    if (socketRef.current) return;

    const connect = () => {
      const ws = getSocket(urlRef.current);
      socketRef.current = ws;

      const onOpen = () => {
        setStatus("open");
        retryRef.current = 0;
      };
      const onClose = () => {
        setStatus("closed");
        clearInterval(timersRef.current.ping);
        const delay = Math.min(30000, 1000 * 2 ** (retryRef.current++));
        timersRef.current.retry = setTimeout(() => {
          // se o hook ainda está montado e usa a mesma URL, reconecta
          if (!socketRef.current) return;
          releaseSocket(urlRef.current);
          socketRef.current = null;
          connect();
        }, delay);
      };
      const onError = () => {
        try { ws.close(); } catch {}
      };
      const onMessage = (ev) => {
        try {
          const msg = JSON.parse(ev.data);
          handlerRef.current?.(msg);
        } catch {
          // ignore frames não-JSON
        }
      };

      ws.addEventListener("open", onOpen);
      ws.addEventListener("close", onClose);
      ws.addEventListener("error", onError);
      ws.addEventListener("message", onMessage);

      // keepalive (alguns proxies/brokers derrubam conexões ociosas)
      timersRef.current.ping = setInterval(() => {
        if (ws.readyState === WebSocket.OPEN) {
          try { ws.send(JSON.stringify({ action: "ping", ts: Date.now() })); } catch {}
        }
      }, 25000);

      // cleanup dos listeners
      return () => {
        clearInterval(timersRef.current.ping);
        clearTimeout(timersRef.current.retry);
        ws.removeEventListener("open", onOpen);
        ws.removeEventListener("close", onClose);
        ws.removeEventListener("error", onError);
        ws.removeEventListener("message", onMessage);
      };
    };

    const cleanup = connect();

    return () => {
      cleanup?.();
      try { socketRef.current?.close(1000, "hook unmounted"); } catch {}
      releaseSocket(urlRef.current);
      socketRef.current = null;
    };
  }, []);

  // API pública do hook
  const onEvent = (fn) => { handlerRef.current = fn; };

  const send = (obj) => {
    const ws = socketRef.current;
    if (ws && ws.readyState === WebSocket.OPEN) {
      ws.send(JSON.stringify(obj));
    }
  };

  // Mantidos por compatibilidade—não são obrigatórios se o backend já faz subscribe
  const subscribe = (topics, select) => {
    send({ action: "subscribe", topics: topics?.length ? topics : ["#"], select: select || null });
  };
  const requestLast = (topics, n = 50, select) => {
    send({ action: "last", topics: topics?.length ? topics : ["#"], n, select: select || null });
  };

  return { status, onEvent, send, subscribe, requestLast };
}
