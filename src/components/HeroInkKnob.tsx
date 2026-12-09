import React, { useRef, useState } from 'react';

interface HeroInkKnobProps {
  value: number; // 0..100
  onChange: (value: number) => void;
  defaultValue?: number;
  phase: 1 | 2 | 3 | 4;
  bypass?: boolean;
}

export const HeroInkKnob: React.FC<HeroInkKnobProps> = ({
  value,
  onChange,
  defaultValue = 38,
  phase,
  bypass = false,
}) => {
  const [dragging, setDragging] = useState(false);
  const startYRef = useRef(0);
  const startValRef = useRef(value);

  // Map 0..100 to -150deg..+150deg to align with the 11 ink dots on BORDE PERILLA.png
  const angleDeg = -150 + (value / 100) * 300;

  const clamp = (v: number) => Math.max(0, Math.min(100, Math.round(v)));

  const handlePointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    e.preventDefault();
    e.currentTarget.setPointerCapture(e.pointerId);
    setDragging(true);
    startYRef.current = e.clientY;
    startValRef.current = value;
  };

  const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragging) return;
    const dy = startYRef.current - e.clientY;
    const sensitivity = e.shiftKey ? 0.18 : 0.55;
    onChange(clamp(startValRef.current + dy * sensitivity));
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragging) return;
    if (e.currentTarget.hasPointerCapture(e.pointerId)) {
      e.currentTarget.releasePointerCapture(e.pointerId);
    }
    setDragging(false);
  };

  const handleWheel = (e: React.WheelEvent<HTMLDivElement>) => {
    e.preventDefault();
    const step = e.shiftKey ? 1 : 3;
    const delta = e.deltaY < 0 ? step : -step;
    onChange(clamp(value + delta));
  };

  const handleKeyDown = (e: React.KeyboardEvent<HTMLDivElement>) => {
    const step = e.shiftKey ? 1 : 5;
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') {
      e.preventDefault();
      onChange(clamp(value + step));
    } else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') {
      e.preventDefault();
      onChange(clamp(value - step));
    } else if (e.key === 'Home') {
      e.preventDefault();
      onChange(0);
    } else if (e.key === 'End') {
      e.preventDefault();
      onChange(100);
    }
  };

  return (
    <div className="flex flex-col items-center select-none">
      <div
        role="slider"
        tabIndex={0}
        aria-label="CRUSH Master Intensity"
        aria-valuemin={0}
        aria-valuemax={100}
        aria-valuenow={value}
        onPointerDown={handlePointerDown}
        onPointerMove={handlePointerMove}
        onPointerUp={handlePointerUp}
        onPointerCancel={handlePointerUp}
        onDoubleClick={() => onChange(defaultValue)}
        onWheel={handleWheel}
        onKeyDown={handleKeyDown}
        title="Drag up/down or scroll to dial CRUSH • Double-click to reset"
        className={`relative w-44 h-44 sm:w-52 sm:h-52 cursor-ns-resize outline-none focus-visible:ring-2 focus-visible:ring-black rounded-full transition-opacity ${
          bypass ? 'opacity-45 grayscale' : 'opacity-100'
        }`}
      >
        {/* Outer hand-drawn tick ring */}
        <img
          src="/assets/borde-perilla.png"
          alt=""
          draggable={false}
          className="absolute inset-0 w-full h-full object-contain pointer-events-none"
        />

        {/* Rotating hand-drawn ink knob */}
        <div
          className="absolute inset-[13%] flex items-center justify-center pointer-events-none"
          style={{
            transform: `rotate(${angleDeg}deg)`,
            transition: dragging ? 'none' : 'transform 60ms ease-out',
          }}
        >
          <img
            src="/assets/perilla.png"
            alt="INKRUSH Main Knob"
            draggable={false}
            className="w-full h-full object-contain drop-shadow-[0_4px_6px_rgba(0,0,0,0.18)]"
          />
        </div>
      </div>

      {/* Stamp Readout */}
      <div className="mt-1 flex items-center gap-2 border-2 border-black bg-white px-3 py-1 shadow-[3px_3px_0px_#000]">
        <span className="font-display text-xs tracking-widest uppercase">CRUSH</span>
        <span className="font-mono-tech text-sm font-bold tabular-nums min-w-[3.2ch] text-right">
          {value}%
        </span>
        <span className="border-l-2 border-black pl-2 font-mono-tech text-[11px] font-bold tracking-wider">
          FASE {phase}
        </span>
      </div>
    </div>
  );
};
