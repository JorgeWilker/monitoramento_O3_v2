// Mantém UM WebSocket por URL (evita reuso incorreto quando a URL muda)
// e fecha o socket automaticamente quando não há mais consumidores.

const sockets = new Map(); // url -> { ws, consumers }

export function getSocket(url) {
  let entry = sockets.get(url);

  // cria novo se não existir ou se estiver fechado
  if (!entry || !entry.ws || entry.ws.readyState === WebSocket.CLOSED) {
    const ws = new WebSocket(url);
    entry = { ws, consumers: 0 };
    sockets.set(url, entry);

    // se o servidor fechar de forma anormal, limpe o cache
    ws.addEventListener("close", () => {
      // se ninguém estiver usando, remova a entrada
      const cur = sockets.get(url);
      if (cur && cur.ws === ws && cur.consumers === 0) {
        sockets.delete(url);
      }
    });
    ws.addEventListener("error", () => {
      // em erro, deixe o hook cuidar do reconnect; aqui só garantimos não reter referência ruim
      const cur = sockets.get(url);
      if (cur && cur.ws === ws && cur.consumers === 0) {
        sockets.delete(url);
      }
    });
  }

  entry.consumers++;
  return entry.ws;
}

export function releaseSocket(url) {
  const entry = sockets.get(url);
  if (!entry) return;

  entry.consumers = Math.max(0, entry.consumers - 1);

  // fecha somente se ninguém mais estiver usando
  if (entry.consumers === 0) {
    try {
      if (entry.ws && entry.ws.readyState === WebSocket.OPEN) {
        entry.ws.close(1000, "no consumers");
      }
    } catch {}
    sockets.delete(url);
  }
}
