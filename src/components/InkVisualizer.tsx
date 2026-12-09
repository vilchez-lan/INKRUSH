import React, { useEffect, useRef, useState } from 'react';
import { InkrushEngine } from '../audio/InkrushEngine';

interface InkVisualizerProps {
  engine: InkrushEngine;
  isPlaying: boolean;
  crush: number;
  bypass: boolean;
}

export const InkVisualizer: React.FC<InkVisualizerProps> = ({
  engine,
  isPlaying,
  crush,
  bypass,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const [mode, setMode] = useState<'wave' | 'spec'>('wave');

  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const ctx = canvas.getContext('2d');
    if (!ctx) return;

    const buffer = new Uint8Array(new ArrayBuffer(512));
    let rafId = 0;

    const draw = () => {
      const width = canvas.width;
      const height = canvas.height;
      ctx.clearRect(0, 0, width, height);

      // Subtle manga halftone grid background
      ctx.fillStyle = '#ffffff';
      ctx.fillRect(0, 0, width, height);

      ctx.strokeStyle = 'rgba(0,0,0,0.08)';
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.moveTo(0, height / 2);
      ctx.lineTo(width, height / 2);
      ctx.moveTo(width / 2, 0);
      ctx.lineTo(width / 2, height);
      ctx.stroke();

      const hasAudio =
        mode === 'wave'
          ? engine.getTimeDomainData(buffer)
          : engine.getFrequencyData(buffer);

      if (mode === 'wave') {
        ctx.strokeStyle = bypass ? 'rgba(0,0,0,0.4)' : '#000000';
        ctx.lineWidth = 2.4;
        ctx.lineJoin = 'round';
        ctx.lineCap = 'round';
        ctx.beginPath();

        const sliceWidth = width / buffer.length;
        for (let i = 0; i < buffer.length; i++) {
          const v = hasAudio ? buffer[i] / 128.0 - 1.0 : 0;
          const x = i * sliceWidth;
          // Add subtle manga ink grit thickness visually at high crush
          const jitter =
            hasAudio && !bypass && crush > 70
              ? (Math.sin(i * 1.7) * (crush - 70)) / 900
              : 0;
          const y = height / 2 + (v + jitter) * (height * 0.42);
          if (i === 0) ctx.moveTo(x, y);
          else ctx.lineTo(x, y);
        }
        ctx.stroke();
      } else {
        const barCount = 32;
        const barWidth = width / barCount;
        ctx.fillStyle = bypass ? 'rgba(0,0,0,0.35)' : '#000000';
        for (let i = 0; i < barCount; i++) {
          const val = hasAudio ? buffer[i * 4] / 255 : 0.04;
          const barH = Math.max(3, val * (height - 8));
          ctx.fillRect(
            i * barWidth + 1.5,
            height - barH - 2,
            Math.max(2, barWidth - 3),
            barH,
          );
        }
      }

      rafId = requestAnimationFrame(draw);
    };

    rafId = requestAnimationFrame(draw);
    return () => cancelAnimationFrame(rafId);
  }, [engine, isPlaying, mode, crush, bypass]);

  return (
    <div className="w-full max-w-[270px] border-2 border-black bg-white shadow-[3px_3px_0px_#000] overflow-hidden">
      <div className="flex items-center justify-between border-b-2 border-black px-2 py-0.5 bg-white">
        <span className="font-mono-tech text-[10px] font-bold tracking-widest uppercase">
          INK SCOPE
        </span>
        <div className="flex items-center gap-1">
          <button
            type="button"
            onClick={() => setMode('wave')}
            className={`px-1.5 py-0.5 font-mono-tech text-[9px] font-bold border border-black transition-colors cursor-pointer ${
              mode === 'wave' ? 'bg-black text-white' : 'bg-white text-black hover:bg-neutral-100'
            }`}
          >
            WAVE
          </button>
          <button
            type="button"
            onClick={() => setMode('spec')}
            className={`px-1.5 py-0.5 font-mono-tech text-[9px] font-bold border border-black transition-colors cursor-pointer ${
              mode === 'spec' ? 'bg-black text-white' : 'bg-white text-black hover:bg-neutral-100'
            }`}
          >
            SPEC
          </button>
        </div>
      </div>
      <canvas
        ref={canvasRef}
        width={260}
        height={64}
        className="w-full h-16 block"
      />
    </div>
  );
};
