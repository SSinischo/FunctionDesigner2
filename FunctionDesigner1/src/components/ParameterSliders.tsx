import React from 'react';
import { ParameterSlider, Node } from '../types';
import { findParams } from '../utils/nodeUtils';

interface ParameterSlidersProps {
  functionTrees: Node[];
  parameterSliders: Record<string, ParameterSlider>;
  onUpdateSlider: (name: string, updates: Partial<ParameterSlider>) => void;
  onToggleSlider: (name: string) => void;
}

export const ParameterSliders: React.FC<ParameterSlidersProps> = ({
  functionTrees,
  parameterSliders,
  onUpdateSlider,
  onToggleSlider,
}) => {
  const [localMin, setLocalMin] = React.useState<Record<string, string>>({});
  const [localMax, setLocalMax] = React.useState<Record<string, string>>({});

  const allParams = React.useMemo(() => {
    const params = new Set<string>();
    functionTrees.forEach(tree => {
      findParams(tree).forEach(p => params.add(p.name));
    });
    return Array.from(params).sort();
  }, [functionTrees]);

  // Sync local state when external state changes
  React.useEffect(() => {
    const newMin: Record<string, string> = {};
    const newMax: Record<string, string> = {};
    allParams.forEach(name => {
      const slider = parameterSliders[name];
      if (slider) {
        if (localMin[name] === undefined || parseFloat(localMin[name]) !== slider.min) {
          newMin[name] = slider.min.toString();
        } else {
          newMin[name] = localMin[name];
        }
        if (localMax[name] === undefined || parseFloat(localMax[name]) !== slider.max) {
          newMax[name] = slider.max.toString();
        } else {
          newMax[name] = localMax[name];
        }
      }
    });
    setLocalMin(newMin);
    setLocalMax(newMax);
  }, [parameterSliders, allParams]);

  if (allParams.length === 0) {
    return (
      <div className="flex flex-col items-center justify-center h-full text-zinc-500 p-8 text-center">
        <p className="text-sm italic">No parameters found in the current function tree.</p>
        <p className="text-[10px] mt-2 uppercase tracking-widest">Add a parameter node to see sliders here.</p>
      </div>
    );
  }

  return (
    <div className="flex flex-col gap-6 p-2 overflow-y-auto h-full">
      {allParams.map(name => {
        const slider = parameterSliders[name] || {
          name,
          min: 0,
          max: 1,
          value: 0.5,
          isActive: false,
        };

        return (
          <div key={name} className="flex flex-col gap-2 bg-zinc-900/50 border border-zinc-800 p-3 rounded-lg relative group">
            <div className="flex items-center justify-between mb-1">
              <span className="text-[10px] font-bold uppercase tracking-widest text-zinc-400">
                {name}
              </span>
              <button
                onClick={() => onToggleSlider(name)}
                className={`text-[10px] font-bold uppercase px-2 py-0.5 rounded border transition-colors ${
                  slider.isActive 
                    ? 'bg-green-500/20 border-green-500/50 text-green-400' 
                    : 'bg-zinc-800 border-zinc-700 text-zinc-500 hover:text-zinc-300'
                }`}
              >
                {slider.isActive ? 'Active' : 'Enable'}
              </button>
            </div>

            <div className="flex items-center gap-3">
              <input
                type="text"
                value={localMin[name] || slider.min.toString()}
                onChange={(e) => {
                  const val = e.target.value;
                  setLocalMin(prev => ({ ...prev, [name]: val }));
                  const num = parseFloat(val);
                  if (!isNaN(num)) onUpdateSlider(name, { min: num });
                }}
                className="w-16 bg-zinc-950 border border-zinc-800 rounded px-1.5 py-1 text-xs font-mono text-zinc-400 outline-none focus:border-zinc-600 transition-colors"
              />
              
              <div className="flex-1 relative flex items-center h-8">
                <input
                  type="range"
                  min={slider.min}
                  max={slider.max}
                  step={(slider.max - slider.min) / 255}
                  value={slider.value}
                  disabled={!slider.isActive}
                  onChange={(e) => onUpdateSlider(name, { value: parseFloat(e.target.value) })}
                  className={`w-full h-1.5 bg-zinc-800 rounded-lg appearance-none cursor-pointer accent-green-500 ${!slider.isActive ? 'opacity-30 cursor-not-allowed' : ''}`}
                />
                {slider.isActive && (
                  <div className="absolute inset-0 flex items-center justify-center pointer-events-none">
                    <span className="bg-zinc-900/80 px-2 py-0.5 rounded border border-zinc-700 text-[10px] font-mono text-white shadow-lg">
                      {slider.value.toFixed(3)}
                    </span>
                  </div>
                )}
              </div>

              <input
                type="text"
                value={localMax[name] || slider.max.toString()}
                onChange={(e) => {
                  const val = e.target.value;
                  setLocalMax(prev => ({ ...prev, [name]: val }));
                  const num = parseFloat(val);
                  if (!isNaN(num)) onUpdateSlider(name, { max: num });
                }}
                className="w-16 bg-zinc-950 border border-zinc-800 rounded px-1.5 py-1 text-xs font-mono text-zinc-400 outline-none focus:border-zinc-600 transition-colors"
              />
            </div>
          </div>
        );
      })}
    </div>
  );
};
