import React from 'react';
import CounterDisplay from './CounterDisplay';

const Header = () => {
  return (
    <header className="sticky top-0 z-50 p-4 sm:p-6 bg-black/30 backdrop-blur-xl border-b border-white/10">
      <div className="container mx-auto flex justify-between items-center">
        <div className="flex items-center gap-3">
          <svg
            xmlns="http://www.w3.org/2000/svg"
            viewBox="0 0 24 24"
            fill="currentColor"
            className="w-8 h-8 text-cyan-400"
          >
            <path d="M12.378 1.602a.75.75 0 00-.756 0L3 6.632l9 5.25 9-5.25-8.622-5.03zM21.75 7.93l-9 5.25v9l8.628-5.032a.75.75 0 00.372-.648V7.93zM11.25 22.18v-9l-9-5.25v8.57a.75.75 0 00.372.648l8.628 5.033z" />
          </svg>
          <h1 className="text-xl font-bold text-gray-100 tracking-wider">
            Painel de Controle
          </h1>
        </div>
        <CounterDisplay />
      </div>
    </header>
  );
};

export default Header;