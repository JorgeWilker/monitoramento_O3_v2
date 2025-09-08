import React from 'react';

const ChartIcon = () => (
  <svg
    xmlns="http://www.w3.org/2000/svg"
    viewBox="0 0 24 24"
    fill="currentColor"
    className="w-5 h-5 mr-2 text-cyan-400"
  >
    <path
      fillRule="evenodd"
      d="M2.25 13.5a8.25 8.25 0 018.25-8.25.75.75 0 01.75.75v6.75H18a.75.75 0 01.75.75 8.25 8.25 0 01-16.5 0z"
      clipRule="evenodd"
    />
    <path
      fillRule="evenodd"
      d="M12.75 3a.75.75 0 01.75-.75 8.25 8.25 0 018.25 8.25.75.75 0 01-.75.75h-7.5a.75.75 0 01-.75-.75V3z"
      clipRule="evenodd"
    />
  </svg>
);

const LineChart = () => {
  return (
    <div className="bg-white/5 backdrop-blur-xl border border-white/10 rounded-2xl shadow-lg p-6 h-full transition-all duration-300 hover:border-white/20">
      <div className="flex items-center mb-4">
        <ChartIcon />
        <h2 className="text-lg font-semibold text-gray-200">Tráfego de Rede</h2>
      </div>
      <div className="w-full h-80 flex items-end justify-center">
        <svg
          className="w-full h-full"
          viewBox="0 0 400 200"
          preserveAspectRatio="none"
        >
          {/* Gradient */}
          <defs>
            <linearGradient id="chartGradient" x1="0" y1="0" x2="0" y2="1">
              <stop offset="0%" stopColor="#22d3ee" stopOpacity="0.4" />
              <stop offset="100%" stopColor="#083344" stopOpacity="0.1" />
            </linearGradient>
          </defs>

          {/* Grid Lines */}
          {[1, 2, 3, 4].map((i) => (
            <line
              key={i}
              x1="0"
              y1={i * 40}
              x2="400"
              y2={i * 40}
              stroke="#FFFFFF"
              strokeWidth="0.5"
              strokeOpacity="0.1"
            />
          ))}

          {/* Chart Path Area */}
          <path
            d="M 0 150 C 40 100, 80 120, 120 80 S 200 20, 240 60 S 320 140, 360 100 L 400 120 L 400 200 L 0 200 Z"
            fill="url(#chartGradient)"
          />

          {/* Chart Line */}
          <path
            d="M 0 150 C 40 100, 80 120, 120 80 S 200 20, 240 60 S 320 140, 360 100 L 400 120"
            fill="none"
            stroke="#22d3ee"
            strokeWidth="2"
          />

          {/* Data Points */}
          {[
            [120, 80],
            [240, 60],
            [360, 100],
          ].map(([cx, cy], i) => (
            <circle
              key={i}
              cx={cx}
              cy={cy}
              r="4"
              fill="#083344"
              stroke="#22d3ee"
              strokeWidth="2"
            />
          ))}
        </svg>
      </div>
      <div className="flex justify-between text-xs text-gray-400 mt-2 px-2">
        <span>-12h</span>
        <span>-6h</span>
        <span>-3h</span>
        <span>Agora</span>
      </div>
    </div>
  );
};

export default LineChart;