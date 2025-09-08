import React from 'react';
import Header from './components/Header';
import LineChart from './components/LineChart';
import DeviceStatus from './components/DeviceStatus';

function App() {
  return (
    <div className="min-h-screen w-full bg-gradient-to-br from-gray-900 via-slate-900 to-indigo-900 text-white font-sans">
      <div className="absolute inset-0 -z-10 h-full w-full bg-white bg-[linear-gradient(to_right,#8080800a_1px,transparent_1px),linear-gradient(to_bottom,#8080800a_1px,transparent_1px)] bg-[size:14px_24px]"></div>

      <Header />

      <main className="p-4 sm:p-6 lg:p-8">
        <div className="container mx-auto">
          <div className="grid grid-cols-1 lg:grid-cols-3 gap-6">

            {/* Main Chart Area */}
            <div className="lg:col-span-2">
              <LineChart />
            </div>

            {/* Side Panel */}
            <div className="flex flex-col gap-6">
              <DeviceStatus />
            </div>

          </div>
        </div>
      </main>
    </div>
  );
}

export default App;