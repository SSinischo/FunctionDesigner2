import React, { useRef, useEffect, useState } from 'react';
import { Play, Pause } from 'lucide-react';
import { Node, RESOLUTION_X, RESOLUTION_Y } from '../types';
import { FormulaInput } from './FormulaInput';

interface PreviewPanelProps {
  node: Node | null;
  data: Float32Array[] | null;
  currentFrame: number;
  setCurrentFrame: (frame: number) => void;
  isPlaying: boolean;
  setIsPlaying: (playing: boolean) => void;
  onFormulaSubmit: (formula: string) => void;
  previewFrequency: number;
  setPreviewFrequency: (freq: number) => void;
  formulaValue: string;
  setFormulaValue: (val: string) => void;
  isParamWithNoValue: boolean;
  formulaInputRef: React.RefObject<HTMLInputElement | null>;
}

const GRID_LINES_X = 16;
const GRID_LINES_Y = 8;

/**
 * The main visualization and playback panel.
 * 
 * It renders the waveform on a canvas and provides controls for audio playback.
 * In Python terms, this is like a Matplotlib plot with interactive widgets.
 */
export const PreviewPanel: React.FC<PreviewPanelProps> = ({ 
  node, data, currentFrame, setCurrentFrame, isPlaying, setIsPlaying, 
  onFormulaSubmit, previewFrequency, setPreviewFrequency, 
  formulaValue, setFormulaValue, isParamWithNoValue, formulaInputRef 
}) => {
  const canvasRef = useRef<HTMLCanvasElement>(null);
  const containerRef = useRef<HTMLDivElement>(null);
  const [hoverInfo, setHoverInfo] = useState<{ x: number, w: number, val: number, screenX: number, screenY: number } | null>(null);

  // Focus the input if it's a parameter with no value (prompting the user to type)
  useEffect(() => {
    if (isParamWithNoValue) {
      formulaInputRef.current?.focus();
      formulaInputRef.current?.select();
    }
  }, [isParamWithNoValue, formulaInputRef]);

  /**
   * Redraws the waveform on the canvas whenever the data or current frame changes.
   * 
   * This is like a Matplotlib update function.
   */
  useEffect(() => {
    if (!canvasRef.current || !containerRef.current) return;
    const ctx = canvasRef.current.getContext('2d');
    if (!ctx) return;
    
    // Handle High DPI displays (Retina)
    const dpr = window.devicePixelRatio || 1;
    const rect = containerRef.current.getBoundingClientRect();
    
    // Set internal resolution to match display resolution
    canvasRef.current.width = rect.width * dpr;
    canvasRef.current.height = rect.height * dpr;
    
    const width = canvasRef.current.width;
    const height = canvasRef.current.height;

    if (!data) {
      ctx.clearRect(0, 0, width, height);
      return;
    }

    const frameData = data[currentFrame];
    ctx.clearRect(0, 0, width, height);
    
    // Scale for DPR (Retina)
    ctx.scale(dpr, dpr);
    const displayWidth = rect.width;
    const displayHeight = rect.height;

    const isMobile = window.innerWidth < 768;

    // Layout: 0.5 | 1 | 0.5 cycles. Total = 2 cycles.
    // The middle cycle is the "main" one being visualized.
    const cycleWidth = isMobile ? displayWidth : displayWidth / 2;

    // --- Draw grid lines ---
    ctx.lineWidth = 1;
    
    // Vertical grid lines
    const gridCount = isMobile ? GRID_LINES_X : GRID_LINES_X * 2;
    for (let i = 0; i <= gridCount; i++) {
      const x = (i / gridCount) * displayWidth;
      const isMajor = Math.abs(x - displayWidth / 2) < 1;
      ctx.strokeStyle = isMajor ? 'rgba(255, 255, 255, 0.3)' : 'rgba(255, 255, 255, 0.05)';
      ctx.beginPath();
      ctx.moveTo(x, 0);
      ctx.lineTo(x, displayHeight);
      ctx.stroke();
    }

    // Horizontal grid lines (representing amplitude)
    for (let i = 0; i <= GRID_LINES_Y; i++) {
      const yVal = 1 - (i / GRID_LINES_Y) * 2; // from 1 to -1 range
      const y = (i / GRID_LINES_Y) * displayHeight;
      const isMajor = Math.abs(yVal - 0.5) < 0.01 || Math.abs(yVal - 0) < 0.01 || Math.abs(yVal + 0.5) < 0.01;
      ctx.strokeStyle = isMajor ? 'rgba(255, 255, 255, 0.3)' : 'rgba(255, 255, 255, 0.05)';
      ctx.beginPath();
      ctx.moveTo(0, y);
      ctx.lineTo(displayWidth, y);
      ctx.stroke();
    }

    if (!isMobile) {
      // Draw dashed vertical markers for cycle boundaries
      ctx.strokeStyle = '#3f3f46';
      ctx.setLineDash([5, 5]);
      ctx.beginPath();
      ctx.moveTo(displayWidth / 4, 0);
      ctx.lineTo(displayWidth / 4, displayHeight);
      ctx.moveTo(3 * displayWidth / 4, 0);
      ctx.lineTo(3 * displayWidth / 4, displayHeight);
      ctx.stroke();
      ctx.setLineDash([]);

      // --- Draw extensions (grey) ---
      // These show the periodic nature of the waveform.
      ctx.strokeStyle = '#52525b';
      ctx.lineWidth = 1;
      ctx.beginPath();
      
      // Left extension (second half of waveform)
      const halfRes = Math.floor(RESOLUTION_X / 2);
      for (let i = 0; i < halfRes; i++) {
        const x = (i / halfRes) * (displayWidth / 4);
        const val = frameData[i + halfRes];
        const y = ((1 - val) / 2) * displayHeight;
        if (i === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      }
      
      // Right extension (first half of waveform)
      for (let i = 0; i < halfRes; i++) {
        const x = (3 * displayWidth / 4) + (i / halfRes) * (displayWidth / 4);
        const val = frameData[i];
        const y = ((1 - val) / 2) * displayHeight;
        if (i === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      }
      ctx.stroke();
    }

    // --- Draw main cycle (green) ---
    ctx.strokeStyle = '#4ade80';
    ctx.lineWidth = 1.5;
    ctx.beginPath();
    const startX = isMobile ? 0 : displayWidth / 4;
    for (let i = 0; i < RESOLUTION_X; i++) {
      const x = startX + (i / (RESOLUTION_X - 1)) * cycleWidth;
      const val = frameData[i];
      const y = ((1 - val) / 2) * displayHeight;
      if (i === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    }
    ctx.stroke();

  }, [data, currentFrame]);

  /**
   * Tracks mouse movement over the canvas to show a tooltip with values.
   */
  const handleMouseMove = (e: React.MouseEvent) => {
    if (!containerRef.current || !data) return;
    const rect = containerRef.current.getBoundingClientRect();
    const screenX = e.clientX - rect.left;
    
    const isMobile = window.innerWidth < 768;
    let w, x, idx;

    if (isMobile) {
      w = screenX / rect.width;
      x = w * 2 - 1;
      idx = Math.floor(w * (RESOLUTION_X - 1));
    } else {
      // Layout: 0.5 | 1 | 0.5 cycles. Total = 2 cycles.
      // Middle cycle is from W/4 to 3W/4.
      w = (screenX / rect.width) * 2 - 0.5;
      x = w * 2 - 1;
      
      // Wrap idx to [0, RESOLUTION_X-1] for periodic display
      idx = Math.floor(w * (RESOLUTION_X - 1));
      while (idx < 0) idx += RESOLUTION_X;
      while (idx >= RESOLUTION_X) idx -= RESOLUTION_X;
    }
    
    if (idx >= 0 && idx < RESOLUTION_X) {
      const val = data[currentFrame][idx];
      const funcY = ((1 - val) / 2) * rect.height;
      setHoverInfo({ x, w, val, screenX, screenY: funcY });
    }
  };

  const y = currentFrame / (RESOLUTION_Y - 1);
  const z = y * 2 - 1;

  return (
    <div className="flex flex-col h-full gap-2">
      <div className="flex items-center gap-4">
        <div className="flex-1">
          <FormulaInput 
            ref={formulaInputRef}
            value={formulaValue}
            onChange={(e: any) => setFormulaValue(e.target.value)}
            onKeyDown={(e: any) => e.key === 'Enter' && onFormulaSubmit(formulaValue)}
            placeholder={
              isParamWithNoValue 
                ? "Enter value or formula for this parameter..." 
                : (node && node.children.length === 0 && (node.type === 'unary_func' || node.type === 'binary_op' || node.type === 'periodic_func' || node.type === 'ternary_op'))
                  ? `Enter formula for ${node.name}...`
                  : "Enter formula (e.g. sin(w*x) + 0.5)..."
            }
            isParamWithNoValue={isParamWithNoValue}
          />
          {node && !node.isValid && (
            <div className={`absolute right-3 top-1/2 -translate-y-1/2 text-xs font-bold uppercase pointer-events-none z-20 ${node.isParamMissing ? 'text-yellow-500' : 'text-red-500'}`}>
              {node.isParamMissing ? 'Missing Params' : 'Invalid'}
            </div>
          )}
        </div>
        
        {/* Frequency control */}
        <div className="flex items-center gap-2 bg-zinc-900 border border-zinc-800 rounded px-2 py-1">
          <span className="text-[10px] text-zinc-500 font-bold uppercase">Freq</span>
          <input 
            type="number"
            value={previewFrequency}
            onChange={(e) => setPreviewFrequency(parseInt(e.target.value) || 0)}
            className="w-16 bg-transparent text-sm font-mono outline-none text-green-500"
          />
          <span className="text-[10px] text-zinc-500">Hz</span>
        </div>
        
        {/* Play/Pause button */}
        <button 
          onClick={() => setIsPlaying(!isPlaying)}
          className={`p-2 rounded-full transition-colors ${isPlaying ? 'bg-green-600 text-white' : 'bg-zinc-800 hover:bg-zinc-700'}`}
        >
          {isPlaying ? <Pause size={20} /> : <Play size={20} />}
        </button>
      </div>

      {/* Waveform Canvas */}
      <div 
        ref={containerRef}
        className="flex-1 bg-black rounded border border-zinc-800 relative overflow-hidden cursor-crosshair"
        onMouseMove={handleMouseMove}
        onMouseLeave={() => setHoverInfo(null)}
      >
        <canvas 
          ref={canvasRef} 
          className="absolute top-0 left-0 w-full h-full image-render-pixel"
        />
        
        {/* Hover Tooltip */}
        {hoverInfo && (
          <>
            {/* Crosshairs */}
            <div className="absolute top-0 bottom-0 w-px bg-white/20 pointer-events-none" style={{ left: hoverInfo.screenX }} />
            <div className="absolute left-0 right-0 h-px bg-white/20 pointer-events-none" style={{ top: hoverInfo.screenY }} />
            
            <div 
              className="absolute bg-zinc-900/90 border border-zinc-700 p-3 rounded text-sm font-mono text-zinc-300 shadow-xl pointer-events-none z-10 flex flex-col gap-1"
              style={{ 
                left: Math.min(hoverInfo.screenX + 10, (containerRef.current?.clientWidth || 0) - 140),
                top: Math.max(10, Math.min(hoverInfo.screenY - 80, (containerRef.current?.clientHeight || 0) - 90))
              }}
            >
              <div className="flex justify-between gap-4">
                <span className="text-zinc-500 uppercase">Value:</span>
                <span className="text-green-400 font-bold">{hoverInfo.val.toFixed(4)}</span>
              </div>
              <div className="flex justify-between gap-4">
                <span className="text-zinc-500 uppercase">X:</span>
                <span className="text-blue-400">{hoverInfo.x.toFixed(4)}</span>
              </div>
              <div className="flex justify-between gap-4">
                <span className="text-zinc-500 uppercase">W:</span>
                <span className="text-blue-400">{hoverInfo.w.toFixed(4)}</span>
              </div>
            </div>
          </>
        )}
      </div>

      {/* Frame Slider */}
      <div className="flex items-center gap-4 text-xs font-mono text-zinc-500">
        <div className="w-24 shrink-0">Frame: {currentFrame}</div>
        <input 
          type="range"
          min={0}
          max={RESOLUTION_Y - 1}
          value={currentFrame}
          onChange={(e) => setCurrentFrame(parseInt(e.target.value))}
          className="flex-1"
        />
        <div className="w-24 flex flex-col items-end leading-tight shrink-0">
          <span>y: {y.toFixed(3)}</span>
          <span>z: {z.toFixed(3)}</span>
        </div>
      </div>
    </div>
  );
};
