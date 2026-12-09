import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { Mic, MicOff, Play, Square, Upload } from 'lucide-react';
import { BUILT_IN_LOOPS, BuiltInLoopId } from './audio/builtInLoops';
import { InkrushEngine, MeterReading, SourceMode } from './audio/InkrushEngine';
import {
  DEFAULT_PARAMS,
  INKRUSH_PRESETS,
  InkrushParams,
} from './audio/inkrushWorklet';
import { InkLevelMeter } from './components/InkLevelMeter';
import { InkRotaryKnob } from './components/InkRotaryKnob';

export function App() {
  const engineRef = useRef<InkrushEngine | null>(null);
  if (!engineRef.current) {
    engineRef.current = new InkrushEngine();
  }
  const engine = engineRef.current;

  const [params, setParams] = useState<InkrushParams>(DEFAULT_PARAMS);
  const [presetIndex, setPresetIndex] = useState<number>(0);
  const [isPlaying, setIsPlaying] = useState(false);
  const [sourceMode, setSourceMode] = useState<SourceMode>('loop');
  const [activeLoop, setActiveLoop] = useState<BuiltInLoopId>('808-break');
  const [uploadedFileName, setUploadedFileName] = useState<string | null>(null);
  const [meter, setMeter] = useState<MeterReading>({ inputDb: -24, outputDb: -24 });
  const [errorMsg, setErrorMsg] = useState<string | null>(null);

  const fileInputRef = useRef<HTMLInputElement | null>(null);
  const latestMeterRef = useRef<MeterReading>({ inputDb: -24, outputDb: -24 });

  useEffect(() => {
    engine.setMeterCallback((reading) => {
      latestMeterRef.current = reading;
    });
    return () => {
      engine.dispose();
    };
  }, [engine]);

  useEffect(() => {
    engine.applyParams(params);
  }, [engine, params]);

  // 60 FPS meter refresh
  useEffect(() => {
    let rafId = 0;
    const tick = () => {
      const m = latestMeterRef.current;
      setMeter((prev) =>
        Math.abs(prev.inputDb - m.inputDb) > 0.08 || Math.abs(prev.outputDb - m.outputDb) > 0.08
          ? m
          : prev,
      );
      rafId = requestAnimationFrame(tick);
    };
    rafId = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(rafId);
  }, []);

  // Crisp 2D comic cut across FASE 1..4 based strictly on CRUSH (0-25, 25-50, 50-75, 75-100)
  const phase: 1 | 2 | 3 | 4 = useMemo(() => {
    if (params.crush >= 75) return 4;
    if (params.crush >= 50) return 3;
    if (params.crush >= 25) return 2;
    return 1;
  }, [params.crush]);

  const cyclePreset = useCallback((delta: number) => {
    setPresetIndex((prev) => {
      const next = (prev + delta + INKRUSH_PRESETS.length) % INKRUSH_PRESETS.length;
      setParams({ ...INKRUSH_PRESETS[next].params });
      return next;
    });
  }, []);

  const handleTogglePlay = async () => {
    setErrorMsg(null);
    try {
      if (isPlaying) {
        engine.stop();
        setIsPlaying(false);
      } else {
        await engine.playCurrentSource();
        setIsPlaying(true);
      }
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : 'Audio error');
      setIsPlaying(false);
    }
  };

  const handleSelectLoop = async (loopId: BuiltInLoopId) => {
    setErrorMsg(null);
    setActiveLoop(loopId);
    setSourceMode('loop');
    try {
      await engine.playLoop(loopId);
      setIsPlaying(true);
    } catch (err) {
      setErrorMsg(err instanceof Error ? err.message : 'Loop error');
    }
  };

  const handleFileLoad = async (file: File) => {
    setErrorMsg(null);
    try {
      const info = await engine.loadAudioFile(file);
      setUploadedFileName(info.name);
      setSourceMode('file');
      setIsPlaying(true);
    } catch {
      setErrorMsg('Could not decode audio file.');
    }
  };

  const handleToggleMic = async () => {
    setErrorMsg(null);
    if (sourceMode === 'mic' && isPlaying) {
      engine.stop();
      setIsPlaying(false);
      setSourceMode('loop');
      return;
    }
    try {
      await engine.enableMic();
      setSourceMode('mic');
      setIsPlaying(true);
    } catch {
      setErrorMsg('Microphone unavailable.');
    }
  };

  const bitsToKnobPercent = (bits: number) => ((16 - bits) / 14) * 100;
  const knobPercentToBits = (pct: number) => 16 - (pct / 100) * 14;

  return (
    <div
      className="min-h-screen w-full bg-[#0c0c0e] flex flex-col items-center justify-center p-3 sm:p-6 gap-3"
      onDragOver={(e) => e.preventDefault()}
      onDrop={(e) => {
        e.preventDefault();
        const file = e.dataTransfer.files?.[0];
        if (file) void handleFileLoad(file);
      }}
    >
      {/* Official 1000 x 700 Minimalist Monochrome Plugin Canvas */}
      <main className="plugin-canvas relative w-full max-w-[1000px] aspect-[1000/700] bg-white rounded-[14px] border-[4px] border-black shadow-[0_24px_70px_rgba(0,0,0,0.85)] overflow-hidden">
        {/* Background Paper Layer */}
        <img
          src="/assets/fondo-white.png"
          alt=""
          draggable={false}
          className="absolute inset-0 w-full h-full object-cover pointer-events-none select-none"
        />

        {/* Bottom Cityscape Layer (X=0, Y=380, 1000x320) */}
        <img
          src="/assets/city.png"
          alt=""
          draggable={false}
          className="absolute left-0 bottom-0 w-full h-[45.71%] object-cover object-bottom pointer-events-none select-none"
        />

        {/* 1. Top-Left Title: INKRUSH (X=45, Y=42) */}
        <h1
          className="font-ink-title absolute text-black leading-none tracking-tight select-none pointer-events-none"
          style={{
            left: '4.5%',
            top: '5.5%',
            fontSize: '3.6cqw',
          }}
        >
          INKRUSH
        </h1>

        {/* 2. Top-Center Preset Selector: <   PRESET   > (X=390, Y=45) */}
        <div
          className="absolute flex items-center justify-between"
          style={{
            left: '39%',
            top: '6.43%',
            width: '22%',
            height: '5.14%',
          }}
        >
          <button
            type="button"
            aria-label="Previous preset"
            onClick={() => cyclePreset(-1)}
            className="font-ink-label text-black hover:opacity-60 active:scale-90 transition-transform cursor-pointer px-2 leading-none"
            style={{ fontSize: '2.5cqw' }}
          >
            &lt;
          </button>
          <span
            className="font-ink-label text-black leading-none tracking-wider uppercase text-center"
            style={{ fontSize: '2.6cqw' }}
          >
            {INKRUSH_PRESETS[presetIndex].name}
          </span>
          <button
            type="button"
            aria-label="Next preset"
            onClick={() => cyclePreset(1)}
            className="font-ink-label text-black hover:opacity-60 active:scale-90 transition-transform cursor-pointer px-2 leading-none"
            style={{ fontSize: '2.5cqw' }}
          >
            &gt;
          </button>
        </div>

        {/* 3. Top-Right BYPASS Knob (X=860, Y=55, 64x64) + BYPASS Label */}
        <div
          className="absolute flex flex-col items-center"
          style={{
            left: '86%',
            top: '7.86%',
            width: '6.4%',
          }}
        >
          <InkRotaryKnob
            label="BYPASS"
            value={params.bypass ? 1 : 0}
            min={0}
            max={1}
            defaultValue={0}
            isToggle
            onChange={(val) =>
              setParams((prev) => ({ ...prev, bypass: val >= 0.5 }))
            }
            className="w-full aspect-square"
          />
          <span
            className="font-ink-label text-black leading-none mt-[6%]"
            style={{ fontSize: '1.65cqw' }}
          >
            BYPASS
          </span>
        </div>

        {/* 4. Center Spiky Creature: 100% static & solid 1.0 opacity comic cut (X=340, Y=110, 320x320) */}
        <div
          className="absolute pointer-events-none select-none"
          style={{
            left: '34%',
            top: '15.71%',
            width: '32%',
            height: '45.71%',
          }}
        >
          <img
            src={`/assets/fase-${phase}.png`}
            alt={`INKRUSH Fase ${phase}`}
            draggable={false}
            className="w-full h-full object-contain"
          />
        </div>

        {/* 5. Left Input Meter: INT (X=80, Y=240) */}
        <div
          className="absolute"
          style={{
            left: '6.6%',
            top: '29.7%',
            width: '8.2%',
            height: '19.6%',
          }}
        >
          <InkLevelMeter
            side="left"
            label="INT"
            levelDb={meter.inputDb}
          />
        </div>

        {/* 6. Right Output Meter: OUT (X=900, Y=240) */}
        <div
          className="absolute"
          style={{
            left: '84.8%',
            top: '29.7%',
            width: '8.2%',
            height: '19.6%',
          }}
        >
          <InkLevelMeter
            side="right"
            label="OUT"
            levelDb={meter.outputDb}
          />
        </div>

        {/* 7. Mid-Left Knob: BITS (X=220, Y=360, 100x100) */}
        <div
          className="absolute flex flex-col items-center"
          style={{
            left: '22%',
            top: '51.43%',
            width: '10%',
          }}
        >
          <InkRotaryKnob
            label="BITS"
            value={bitsToKnobPercent(params.bits)}
            min={0}
            max={100}
            defaultValue={bitsToKnobPercent(DEFAULT_PARAMS.bits)}
            onChange={(pct) =>
              setParams((prev) => ({ ...prev, bits: knobPercentToBits(pct) }))
            }
            className="w-full aspect-square"
          />
          <span
            className="font-ink-label text-black leading-none mt-[6%]"
            style={{ fontSize: '2cqw' }}
          >
            BITS
          </span>
        </div>

        {/* 8. Mid-Right Knob: MIX (X=680, Y=360, 100x100) */}
        <div
          className="absolute flex flex-col items-center"
          style={{
            left: '68%',
            top: '51.43%',
            width: '10%',
          }}
        >
          <InkRotaryKnob
            label="MIX"
            value={params.mix}
            min={0}
            max={100}
            defaultValue={DEFAULT_PARAMS.mix}
            onChange={(val) => setParams((prev) => ({ ...prev, mix: val }))}
            className="w-full aspect-square"
          />
          <span
            className="font-ink-label text-black leading-none mt-[6%]"
            style={{ fontSize: '2cqw' }}
          >
            MIX
          </span>
        </div>

        {/* 9. Bottom-Center Main Knob: CRUSH (X=430, Y=510, 140x140) + MIN / CRUSH / MAX */}
        <div
          className="absolute flex flex-col items-center"
          style={{
            left: '43%',
            top: '72.86%',
            width: '14%',
          }}
        >
          <InkRotaryKnob
            label="CRUSH"
            value={params.crush}
            min={0}
            max={100}
            defaultValue={DEFAULT_PARAMS.crush}
            onChange={(val) => setParams((prev) => ({ ...prev, crush: val }))}
            className="w-full aspect-square"
          />
          <div className="w-[140%] flex items-baseline justify-between mt-[4%] px-1">
            <span
              className="font-ink-label text-black leading-none"
              style={{ fontSize: '1.6cqw' }}
            >
              MIN
            </span>
            <span
              className="font-ink-label text-black leading-none"
              style={{ fontSize: '2.2cqw' }}
            >
              CRUSH
            </span>
            <span
              className="font-ink-label text-black leading-none"
              style={{ fontSize: '1.6cqw' }}
            >
              MAX
            </span>
          </div>
        </div>
      </main>

      {/* Discreet Studio Audio Audition Strip (outside plugin window) */}
      <div className="w-full max-w-[1000px] flex flex-wrap items-center justify-between gap-2 px-1 text-neutral-300">
        <div className="flex flex-wrap items-center gap-2">
          <button
            type="button"
            onClick={() => void handleTogglePlay()}
            className={`flex items-center gap-1.5 px-3 py-1.5 font-mono-tech text-[11px] font-bold uppercase border transition-colors cursor-pointer ${
              isPlaying
                ? 'bg-white text-black border-white'
                : 'bg-transparent text-white border-neutral-700 hover:border-white'
            }`}
          >
            {isPlaying ? (
              <>
                <Square className="w-3 h-3 fill-current" />
                STOP
              </>
            ) : (
              <>
                <Play className="w-3 h-3 fill-current" />
                TEST AUDIO
              </>
            )}
          </button>

          {BUILT_IN_LOOPS.map((loop) => {
            const active = sourceMode === 'loop' && activeLoop === loop.id;
            return (
              <button
                key={loop.id}
                type="button"
                onClick={() => void handleSelectLoop(loop.id)}
                className={`px-2 py-1 font-mono-tech text-[10px] uppercase border transition-colors cursor-pointer ${
                  active
                    ? 'border-white text-white bg-neutral-800'
                    : 'border-transparent text-neutral-400 hover:text-white'
                }`}
              >
                {loop.label}
              </button>
            );
          })}
        </div>

        <div className="flex items-center gap-2">
          <input
            ref={fileInputRef}
            type="file"
            accept="audio/*"
            className="hidden"
            onChange={(e) => {
              const file = e.target.files?.[0];
              if (file) void handleFileLoad(file);
              e.target.value = '';
            }}
          />
          <button
            type="button"
            onClick={() => fileInputRef.current?.click()}
            className="flex items-center gap-1 px-2.5 py-1.5 font-mono-tech text-[10px] uppercase border border-neutral-700 hover:border-white text-neutral-200 cursor-pointer"
          >
            <Upload className="w-3 h-3" />
            <span className="max-w-[120px] truncate">
              {sourceMode === 'file' && uploadedFileName ? uploadedFileName : 'LOAD AUDIO'}
            </span>
          </button>
          <button
            type="button"
            onClick={() => void handleToggleMic()}
            className={`flex items-center gap-1 px-2.5 py-1.5 font-mono-tech text-[10px] uppercase border cursor-pointer ${
              sourceMode === 'mic' && isPlaying
                ? 'bg-white text-black border-white'
                : 'border-neutral-700 hover:border-white text-neutral-200'
            }`}
          >
            {sourceMode === 'mic' && isPlaying ? (
              <Mic className="w-3 h-3" />
            ) : (
              <MicOff className="w-3 h-3" />
            )}
            MIC
          </button>
        </div>

        {errorMsg && (
          <div className="w-full font-mono-tech text-[11px] text-red-400">
            {errorMsg}
          </div>
        )}
      </div>
    </div>
  );
}

export default App;
