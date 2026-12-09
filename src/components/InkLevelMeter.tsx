import React from 'react';

interface InkLevelMeterProps {
  side: 'left' | 'right';
  label: 'INT' | 'OUT';
  levelDb: number; // -24..0
}

const TOTAL_SEGMENTS = 12;
const DB_MARKS = [
  { topPct: 0, text: '0' },
  { topPct: 33.333, text: '6' },
  { topPct: 66.667, text: '12' },
  { topPct: 100, text: '24' },
];

export const InkLevelMeter: React.FC<InkLevelMeterProps> = ({
  side,
  label,
  levelDb,
}) => {
  const clamped = Math.max(-24, Math.min(0, levelDb));

  // Piecewise uniform dB mapping matching equidistant 0 / 6 / 12 / 24 marks
  let norm = 0;
  if (clamped >= -6) {
    norm = 2 / 3 + ((clamped + 6) / 6) * (1 / 3);
  } else if (clamped >= -12) {
    norm = 1 / 3 + ((clamped + 12) / 6) * (1 / 3);
  } else {
    norm = ((clamped + 24) / 12) * (1 / 3);
  }
  norm = Math.max(0, Math.min(1, norm));

  const activeSegments =
    clamped <= -23.8
      ? 0
      : Math.min(TOTAL_SEGMENTS, Math.max(1, Math.ceil(norm * TOTAL_SEGMENTS)));
  const isLeft = side === 'left';

  // Segment height ~5.5px / 105px = 5.24%
  const segHeightPct = 5.24;
  const segStepPct = (100 - segHeightPct) / (TOTAL_SEGMENTS - 1);

  return (
    <div className="flex flex-col items-center select-none w-full h-full">
      {/* INT / OUT Title */}
      <div className={`w-full flex ${isLeft ? 'justify-start' : 'justify-end'} mb-[13%]`}>
        <span
          className="font-ink-label text-black leading-none tracking-wide w-[28%] text-center"
          style={{ fontSize: '2.1cqw' }}
        >
          {label}
        </span>
      </div>

      {/* Unified meterBounds (105px reference height) */}
      <div
        className={`relative flex-1 w-full flex items-stretch ${
          isLeft ? 'flex-row' : 'flex-row-reverse'
        }`}
      >
        {/* Segmented Black Ink Bars */}
        <div className="relative w-[28%] h-full">
          {Array.from({ length: TOTAL_SEGMENTS }).map((_, i) => {
            if (i >= activeSegments) return null;
            const bottomPct = i * segStepPct;
            return (
              <div
                key={i}
                className="absolute left-[12%] right-[12%] bg-black"
                style={{
                  height: `${segHeightPct}%`,
                  bottom: `${bottomPct}%`,
                }}
              />
            );
          })}
        </div>

        {/* Equidistant dB Scale Labels (0%, 33.3%, 66.6%, 100%) */}
        <div className="relative flex-1 h-full">
          {DB_MARKS.map((mark) => (
            <div
              key={mark.text}
              className={`absolute flex items-center font-ink-label text-black leading-none whitespace-nowrap ${
                isLeft ? 'left-[14%]' : 'right-[14%]'
              }`}
              style={{
                top: `${mark.topPct}%`,
                transform: 'translateY(-50%)',
                fontSize: '1.65cqw',
              }}
            >
              {isLeft ? `- ${mark.text}` : `${mark.text} -`}
            </div>
          ))}
        </div>
      </div>
    </div>
  );
};
