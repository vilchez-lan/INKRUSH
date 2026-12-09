import React, { useRef, useState } from 'react';

interface InkRotaryKnobProps {
  label: string;
  value: number;
  min: number;
  max: number;
  defaultValue: number;
  onChange: (next: number) => void;
  isToggle?: boolean;
  className?: string;
}

export const InkRotaryKnob: React.FC<InkRotaryKnobProps> = ({
  label,
  value,
  min,
  max,
  defaultValue,
  onChange,
  isToggle = false,
  className = '',
}) => {
  const [dragging, setDragging] = useState(false);
  const startYRef = useRef(0);
  const startValRef = useRef(value);
  const movedRef = useRef(false);

  const norm = Math.max(0, Math.min(1, (value - min) / (max - min)));
  // Match BORDE PERILLA.png 11-dot sweep (-150deg to +150deg)
  const angleDeg = isToggle ? (value >= 0.5 ? 150 : 0) : -150 + norm * 300;

  const clamp = (v: number) => Math.max(min, Math.min(max, v));

  const handlePointerDown = (e: React.PointerEvent<HTMLDivElement>) => {
    e.preventDefault();
    e.currentTarget.setPointerCapture(e.pointerId);
    setDragging(true);
    movedRef.current = false;
    startYRef.current = e.clientY;
    startValRef.current = value;
  };

  const handlePointerMove = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragging || isToggle) return;
    const dy = startYRef.current - e.clientY;
    if (Math.abs(dy) > 2) movedRef.current = true;
    const range = max - min;
    const sensitivity = e.shiftKey ? 0.002 : 0.006;
    onChange(clamp(startValRef.current + dy * range * sensitivity));
  };

  const handlePointerUp = (e: React.PointerEvent<HTMLDivElement>) => {
    if (!dragging) return;
    if (e.currentTarget.hasPointerCapture(e.pointerId)) {
      e.currentTarget.releasePointerCapture(e.pointerId);
    }
    setDragging(false);
    if (isToggle && !movedRef.current) {
      onChange(value >= 0.5 ? min : max);
    }
  };

  const handleWheel = (e: React.WheelEvent<HTMLDivElement>) => {
    if (isToggle) return;
    e.preventDefault();
    const step = ((max - min) / 30) * (e.deltaY < 0 ? 1 : -1);
    onChange(clamp(value + step));
  };

  const handleKeyDown = (e: React.KeyboardEvent<HTMLDivElement>) => {
    if (isToggle) {
      if (e.key === 'Enter' || e.key === ' ') {
        e.preventDefault();
        onChange(value >= 0.5 ? min : max);
      }
      return;
    }
    const step = (max - min) / 20;
    if (e.key === 'ArrowUp' || e.key === 'ArrowRight') {
      e.preventDefault();
      onChange(clamp(value + step));
    } else if (e.key === 'ArrowDown' || e.key === 'ArrowLeft') {
      e.preventDefault();
      onChange(clamp(value - step));
    }
  };

  return (
    <div
      role={isToggle ? 'switch' : 'slider'}
      tabIndex={0}
      aria-label={label}
      aria-checked={isToggle ? value >= 0.5 : undefined}
      aria-valuemin={isToggle ? undefined : min}
      aria-valuemax={isToggle ? undefined : max}
      aria-valuenow={isToggle ? undefined : Number(value.toFixed(1))}
      onPointerDown={handlePointerDown}
      onPointerMove={handlePointerMove}
      onPointerUp={handlePointerUp}
      onPointerCancel={handlePointerUp}
      onDoubleClick={() => !isToggle && onChange(defaultValue)}
      onWheel={handleWheel}
      onKeyDown={handleKeyDown}
      className={`relative select-none outline-none focus-visible:ring-2 focus-visible:ring-black rounded-full ${
        isToggle ? 'cursor-pointer' : 'cursor-ns-resize'
      } ${className}`}
    >
      <img
        src="/assets/borde-perilla.png"
        alt=""
        draggable={false}
        className="absolute inset-0 w-full h-full object-contain pointer-events-none"
      />
      <div
        className="absolute inset-[13%] flex items-center justify-center pointer-events-none"
        style={{
          transform: `rotate(${angleDeg}deg)`,
          transition: dragging ? 'none' : 'transform 60ms ease-out',
        }}
      >
        <img
          src="/assets/perilla.png"
          alt={label}
          draggable={false}
          className="w-full h-full object-contain"
        />
      </div>
    </div>
  );
};
