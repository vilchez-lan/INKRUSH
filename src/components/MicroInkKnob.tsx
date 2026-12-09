import React, { useRef, useState } from 'react';

interface MicroInkKnobProps {
  label: string;
  value: number;
  min: number;
  max: number;
  step?: number;
  defaultValue: number;
  unit?: string;
  formatValue?: (val: number) => string;
  onChange: (value: number) => void;
  disabled?: boolean;
}

export const MicroInkKnob: React.FC<MicroInkKnobProps> = ({
  label,
  value,
  min,
  max,
  step = 1,
  defaultValue,
  unit = '',
  formatValue,
  onChange,
  disabled = false,
}) => {
  const [dragging, setDragging] = useState(false);
  const startYRef = useRef(0);
  const startValRef = useRef(value);

  const norm = (value - min) / (max - min);
  const angleDeg = -140 + norm * 280;

  const quantize = (raw: number) => {
    const clamped = Math.max(min, Math.min(max, raw));
    const snapped = Math.round((clamped - min) / step) * step + min;
    return Number(snapped.toFixed(2));
  };

  const handlePointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    if (disabled) return;
    e.preventDefault();
    e.currentTarget.setPointerCapture(e.pointerId);
    setDragging(true);
    startYRef.current = e.clientY;
    startValRef.current = value;
  };

  const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragging || disabled) return;
    const dy = startYRef.current - e.clientY;
    const range = max - min;
    const factor = e.shiftKey ? 0.0018 : 0.0055;
    onChange(quantize(startValRef.current + dy * range * factor));
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragging) return;
    if (e.currentTarget.hasPointerCapture(e.pointerId)) {
      e.currentTarget.releasePointerCapture(e.pointerId);
    }
    setDragging(false);
  };

  const handleWheel = (e: React.WheelEvent<HTMLDivElement>) => {
    if (disabled) return;
    e.preventDefault();
    const inc = step * (e.shiftKey ? 1 : 2);
    onChange(quantize(value + (e.deltaY < 0 ? inc : -inc)));
  };

  const handleKeyDown = (e: React.KeyboardEvent<HTMLDivElement>) => {
    if (disabled) return;
    const inc = step * (e.shiftKey ? 1 : 4);
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') {
      e.preventDefault();
      onChange(quantize(value + inc));
    } else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') {
      e.preventDefault();
      onChange(quantize(value - inc));
    }
  };

  const displayText = formatValue
    ? formatValue(value)
    : `${Number.isInteger(step) ? Math.round(value) : value.toFixed(1)}${unit}`;

  return (
    <div
      className={`flex flex-col items-center gap-1 select-none transition-opacity ${
        disabled ? 'opacity-40' : 'opacity-100'
      }`}
    >
      <span className="font-display text-[10px] tracking-[0.14em] uppercase text-black">
        {label}
      </span>

      <div
        role="slider"
        tabIndex={0}
        aria-label={label}
        aria-valuemin={min}
        aria-valuemax={max}
        aria-valuenow={value}
        onPointerDown={handlePointerDown}
        onPointerMove={handlePointerMove}
        onPointerUp={handlePointerUp}
        onPointerCancel={handlePointerUp}
        onDoubleClick={() => !disabled && onChange(defaultValue)}
        onWheel={handleWheel}
        onKeyDown={handleKeyDown}
        title={`${label}: ${displayText} • Drag or scroll • Double-click to reset`}
        className="relative w-12 h-12 sm:w-14 sm:h-14 cursor-ns-resize outline-none focus-visible:ring-2 focus-visible:ring-black rounded-full"
      >
        <svg viewBox="0 0 64 64" className="w-full h-full overflow-visible">
          {/* Hand-drawn outer ink dots */}
          {[-140, -93, -47, 0, 47, 93, 140].map((deg) => {
            const rad = ((deg - 90) * Math.PI) / 180;
            const x = 32 + Math.cos(rad) * 28;
            const y = 32 + Math.sin(rad) * 28;
            return <circle key={deg} cx={x} cy={y} r={1.8} fill="#000" />;
          })}

          {/* Ink knob body */}
          <circle
            cx="32"
            cy="32"
            r="21"
            fill="#fff"
            stroke="#000"
            strokeWidth="3.2"
          />
          <circle
            cx="32"
            cy="32"
            r="17"
            fill="none"
            stroke="#000"
            strokeWidth="1.2"
            strokeDasharray="18 3 10 2"
          />

          {/* Rotating pointer */}
          <g
            transform={`rotate(${angleDeg} 32 32)`}
            style={{
              transition: dragging ? 'none' : 'transform 50ms ease-out',
            }}
          >
            <polygon points="32,8 28.5,20 35.5,20" fill="#000" />
            <line
              x1="32"
              y1="15"
              x2="32"
              y2="29"
              stroke="#000"
              strokeWidth="2.6"
              strokeLinecap="round"
            />
          </g>
        </svg>
      </div>

      <span className="font-mono-tech text-[10px] font-bold tracking-tight bg-white border border-black px-1.5 py-0.5 leading-none tabular-nums shadow-[2px_2px_0px_#000]">
        {displayText}
      </span>
    </div>
  );
};
