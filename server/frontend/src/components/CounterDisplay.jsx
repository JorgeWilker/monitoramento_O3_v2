import React, { useState, useEffect } from 'react';

const CounterDisplay = () => {
  const [count, setCount] = useState(1483);

  useEffect(() => {
    const interval = setInterval(() => {
      setCount(prevCount => prevCount + Math.floor(Math.random() * 10) - 4);
    }, 1500);
    return () => clearInterval(interval);
  }, []);

  return (
    <div className="bg-white/5 backdrop-blur-xl border border-white/10 rounded-full px-4 py-2 flex items-center gap-3">
       <span className="relative flex h-2.5 w-2.5">
            <span className="animate-ping absolute inline-flex h-full w-full rounded-full bg-red-400 opacity-75"></span>
            <span className="relative inline-flex rounded-full h-2.5 w-2.5 bg-red-500"></span>
          </span>
      <span className="text-sm text-gray-300">Eventos/s:</span>
      <span className="text-md font-bold text-white tracking-wider">
        {count.toLocaleString('pt-BR')}
      </span>
    </div>
  );
};

export default CounterDisplay;