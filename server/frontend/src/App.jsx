// App.jsx
import React, { useEffect, useRef, useState } from 'react';
import Header from './components/Header';
import LineChart from './components/LineChart';
import DeviceStatus from './components/DeviceStatus';
import { useMqttWs } from './useMqttWs';

const WS_URL = import.meta.env.VITE_WS_URL || 'ws://127.0.0.1:8000/ws?topics=%23';



export default function App() {
  const { status, onEvent } = useMqttWs(WS_URL);
  const [events, setEvents] = useState([]);
  const MAX_EVENTS = 500;
  const bootDone = useRef(false);

  useEffect(() => {
    onEvent((msg) => {
      if (!msg || typeof msg !== 'object') return;
      if (msg.hello) return;
      if (Array.isArray(msg.bootstrap)) {
        if (!bootDone.current) {
          bootDone.current = true;
          setEvents(prev => [...prev, ...msg.bootstrap].slice(-MAX_EVENTS));
        }
        return;
      }
      if ('ts' in msg && ('id' in msg || 'value' in msg)) {
        setEvents(prev => [...prev, msg].slice(-MAX_EVENTS));
      }
    });
  }, [onEvent]);

  const uiStatus =
    status === 'open' ? 'connected' :
    status === 'closed' ? 'disconnected' :
    'connecting';

  const lastEvent = events.at(-1) || null;

  return (
    <div className="min-h-screen w-full bg-gradient-to-br from-gray-900 via-slate-900 to-indigo-900 text-white">
      <Header connectionStatus={uiStatus} />
      <main className="p-4 sm:p-6 lg:p-8">
        <div className="container mx-auto grid grid-cols-1 lg:grid-cols-3 gap-6">
          <div className="lg:col-span-2">
            <LineChart title="Monitoramento O3" status={uiStatus} data={events} />
          </div>
          <div className="flex flex-col gap-6">
            <DeviceStatus status={uiStatus} msg={lastEvent} />
          </div>
        </div>
      </main>
    </div>
  );
}
