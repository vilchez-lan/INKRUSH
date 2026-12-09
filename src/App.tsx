import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import {
  Download,
  Mic,
  MicOff,
  Play,
  Power,
  RotateCcw,
  Square,
  Upload,
} from 'lucide-react';
import {
  BUILT_IN_LOOPS,
  BuiltInLoopId,
} from './audio/builtInLoops';
import { InkrushEngine, MeterReading, SourceMode } from './audio/InkrushEngine';
import {
  DEFAULT_PARAMS,
  INKRUSH_PRESETS,
  InkrushParams,
} from './audio/inkrushWorklet';
import { HeroInkKnob } from './components/HeroInkKnob';
import { InkVisualizer } from './components/InkVisualizer';
import { MicroInkKnob } from './components/MicroInkKnob';

const PHASE_COPY: Record<1 | 2 | 3 | 4, { title: string; subtitle: string }> = {
  1: { title: 'FASE 01 / DORMANT', subtitle: 'Subtle Ink Warmth' },
  2: { title: 'FASE 02 / GRIN', subtitle: 'Asymmetric Crunch' },
  3: { title: 'FASE 03 / MANIC', subtitle: 'Wavefold & Bit Shred' },
  4: { title: 'FASE 04 / OVERLOAD', subtitle: 'Dripping Ink Chaos' },
};

export function App() {
  const engineRef = useRef<InkrushEngine | null>(null);
  if (!engineRef.current) {
    engineRef.current = new InkrushEngine();
  }
  const engine = engineRef.current;

  const [params, setParams] = useState<InkrushParams>(DEFAULT_PARAMS);
  const [activePresetId, setActivePresetId] = useState<string>('street-grin');
  const [isPlaying, setIsPlaying] = useState(false);
  const [sourceMode, setSourceMode] = useState<SourceMode>('loop');
  const [activeLoop, setActiveLoop] = useState<BuiltInLoopId>('808-break');
  const [uploadedFileName, setUploadedFileName] = useState<string | null>(null);
  const [meter, setMeter] = useState<MeterReading>({ rms: 0, peak: 0 });
  const [errorMsg, setErrorMsg] = useState<string | null>(null);
  const [isExporting, setIsExporting] = useState(false);
  const [dragOver, setDragOver] = useState(false);

  const fileInputRef = useRef<HTMLInputElement | null>(null);

  useEffect(() => {
    engine.setMeterCallback((reading) => {
      setMeter(reading);
    });
    return () => {
      engine.dispose();
    };
  }, [engine]);

  useEffect(() => {
    engine.applyParams(params);
  }, [engine, params]);

  // Determine visual creature phase from CRUSH + audio RMS energy
  const effectiveIntensity = useMemo(() => {
    if (params.bypass) return 0;
    const dynamicBoost = isPlaying ? Math.min(18, meter.rms * 24) : 0;
    return Math.min(100, params.crush + dynamicBoost * 0.55);
  }, [params.crush, params.bypass, isPlaying, meter.rms]);

  const phase: 1 | 2 | 3 | 4 = useMemo(() => {
    if (effectiveIntensity < 25) return 1;
    if (effectiveIntensity < 55) return 2;
    if (effectiveIntensity < 82) return 3;
    return 4;
  }, [effectiveIntensity]);

  const updateParam = useCallback(
    <K extends keyof InkrushParams>(key: K, val: InkrushParams[K]) => {
      setParams((prev) => ({ ...prev, [key]: val }));
      setActivePresetId('custom');
    },
    [],
  );

  const handleCrushChange = useCallback((nextCrush: number) => {
    setParams((prev) => ({ ...prev, crush: nextCrush }));
    setActivePresetId('custom');
  }, []);

  const applyPreset = useCallback((presetId: string) => {
    const preset = INKRUSH_PRESETS.find((p) => p.id === presetId);
    if (!preset) return;
    setParams({ ...preset.params });
    setActivePresetId(preset.id);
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
      setErrorMsg(err instanceof Error ? err.message : 'Unable to start audio');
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
      setErrorMsg(err instanceof Error ? err.message : 'Unable to play loop');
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
      setErrorMsg('Unsupported or unreadable audio file.');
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
      setErrorMsg('Microphone permission denied or unavailable.');
    }
  };

  const handleExportWav = async () => {
    setErrorMsg(null);
    setIsExporting(true);
    try {
      const { blob, filename } = await engine.exportProcessedWav();
      const url = URL.createObjectURL(blob);
      const a = document.createElement('a');
      a.href = url;
      a.download = filename;
      document.body.appendChild(a);
      a.click();
      a.remove();
      URL.revokeObjectURL(url);
    } catch {
      setErrorMsg('WAV export failed.');
    } finally {
      setIsExporting(false);
    }
  };

  const meterPercent = Math.min(100, Math.round(meter.peak * 100));
  const shouldShake =
    isPlaying && !params.bypass && (phase === 4 || (phase === 3 && meter.peak > 0.65));

  return (
    <div
      className="min-h-screen w-full bg-[#0c0c0e] flex flex-col items-center justify-center p-2 sm:p-5 gap-3"
      onDragOver={(e) => {
        e.preventDefault();
        setDragOver(true);
      }}
      onDragLeave={() => setDragOver(false)}
      onDrop={(e) => {
        e.preventDefault();
        setDragOver(false);
        const file = e.dataTransfer.files?.[0];
        if (file) void handleFileLoad(file);
      }}
    >
      {/* Main VST Plugin Window (4:3 faceplate matching FONDO WHITE.png) */}
      <main
        className={`relative w-full max-w-[960px] rounded-sm border-[3px] border-black shadow-[0_24px_70px_rgba(0,0,0,0.85)] overflow-hidden bg-white ${
          dragOver ? 'ring-4 ring-white' : ''
        }`}
      >
        {/* Background paper layer */}
        <img
          src="/assets/fondo-white.png"
          alt=""
          draggable={false}
          className="absolute inset-0 w-full h-full object-cover pointer-events-none select-none"
        />

        {/* Ink cityscape framing the bottom left & right */}
        <img
          src="/assets/city.png"
          alt=""
          draggable={false}
          className="absolute bottom-0 left-0 right-0 w-full h-auto max-h-[48%] object-cover object-bottom pointer-events-none select-none opacity-95"
        />

        {/* Plugin Foreground Layout */}
        <div className="relative z-10 flex flex-col justify-between min-h-[600px] sm:min-h-[680px] p-4 sm:p-6">
          {/* Top Plugin Bezel Strip */}
          <header className="flex flex-wrap items-center justify-between gap-2 border-b-[2.5px] border-black pb-3">
            <div className="flex items-center gap-3">
              <div className="bg-black text-white px-3 py-1 shadow-[3px_3px_0px_rgba(0,0,0,0.28)]">
                <h1 className="font-display text-xl sm:text-2xl tracking-[0.14em] leading-none">
                  INKRUSH
                </h1>
              </div>
              <div className="hidden sm:flex flex-col leading-tight">
                <span className="font-mono-tech text-[11px] font-bold tracking-widest uppercase">
                  {PHASE_COPY[phase].title}
                </span>
                <span className="font-mono-tech text-[10px] text-neutral-600 uppercase">
                  {PHASE_COPY[phase].subtitle}
                </span>
              </div>
            </div>

            {/* Presets + Bypass + Reset */}
            <div className="flex flex-wrap items-center gap-2">
              <select
                aria-label="Preset Selector"
                value={activePresetId}
                onChange={(e) => applyPreset(e.target.value)}
                className="border-2 border-black bg-white px-2.5 py-1 font-mono-tech text-xs font-bold uppercase tracking-wider shadow-[2px_2px_0px_#000] outline-none cursor-pointer"
              >
                {activePresetId === 'custom' && (
                  <option value="custom">CUSTOM INK</option>
                )}
                {INKRUSH_PRESETS.map((preset) => (
                  <option key={preset.id} value={preset.id}>
                    {preset.name}
                  </option>
                ))}
              </select>

              <button
                type="button"
                onClick={() => {
                  setParams({ ...DEFAULT_PARAMS });
                  setActivePresetId('street-grin');
                }}
                title="Reset all knobs to default"
                className="flex items-center gap-1 border-2 border-black bg-white hover:bg-neutral-100 px-2 py-1 font-mono-tech text-xs font-bold shadow-[2px_2px_0px_#000] active:translate-x-[1px] active:translate-y-[1px] cursor-pointer"
              >
                <RotateCcw className="w-3.5 h-3.5" />
                <span className="hidden md:inline">INIT</span>
              </button>

              <button
                type="button"
                onClick={() => updateParam('bypass', !params.bypass)}
                aria-pressed={params.bypass}
                className={`flex items-center gap-1.5 border-2 border-black px-2.5 py-1 font-mono-tech text-xs font-bold uppercase tracking-wider shadow-[2px_2px_0px_#000] active:translate-x-[1px] active:translate-y-[1px] cursor-pointer transition-colors ${
                  params.bypass
                    ? 'bg-white text-black'
                    : 'bg-black text-white'
                }`}
              >
                <Power className="w-3.5 h-3.5" />
                {params.bypass ? 'BYPASSED' : 'ACTIVE'}
              </button>
            </div>
          </header>

          {/* Center Hero Stage: Creature Mascot + Master Knob + Scope */}
          <section className="flex-1 grid grid-cols-1 md:grid-cols-12 items-center gap-4 py-3">
            {/* Left/Center Creature Mascot (FASE 1 - FASE 4) */}
            <div className="md:col-span-6 flex flex-col items-center justify-center relative">
              <div
                className={`relative w-60 h-72 sm:w-72 sm:h-84 flex items-center justify-center ${
                  shouldShake ? 'animate-ink-shake' : ''
                }`}
                style={{
                  transform:
                    isPlaying && !params.bypass
                      ? `scale(${1 + Math.min(0.055, meter.rms * 0.08)})`
                      : 'scale(1)',
                  transition: 'transform 65ms ease-out',
                }}
              >
                {[1, 2, 3, 4].map((p) => (
                  <img
                    key={p}
                    src={`/assets/fase-${p}.png`}
                    alt={`INKRUSH Creature Phase ${p}`}
                    draggable={false}
                    className={`absolute inset-0 w-full h-full object-contain pointer-events-none select-none transition-opacity duration-150 ${
                      phase === p ? 'opacity-100' : 'opacity-0'
                    } ${params.bypass ? 'opacity-45' : ''}`}
                  />
                ))}
              </div>
            </div>

            {/* Right Hero Master CRUSH Knob + Scope + Output Meter */}
            <div className="md:col-span-6 flex flex-col items-center justify-center gap-4">
              <HeroInkKnob
                value={params.crush}
                onChange={handleCrushChange}
                phase={phase}
                bypass={params.bypass}
              />

              <InkVisualizer
                engine={engine}
                isPlaying={isPlaying}
                crush={params.crush}
                bypass={params.bypass}
              />

              {/* Peak Ink Bar */}
              <div className="w-full max-w-[270px] flex items-center gap-2">
                <span className="font-mono-tech text-[10px] font-bold tracking-wider">
                  OUT
                </span>
                <div className="flex-1 h-2.5 border-2 border-black bg-white p-[1px]">
                  <div
                    className="h-full bg-black transition-[width] duration-75"
                    style={{ width: `${meterPercent}%` }}
                  />
                </div>
                <span className="font-mono-tech text-[10px] font-bold tabular-nums w-8 text-right">
                  {meterPercent}%
                </span>
              </div>
            </div>
          </section>

          {/* Bottom Secondary Ink Knobs Strip (cleanly elevated over cityscape) */}
          <section className="flex flex-wrap items-center justify-center gap-3 sm:gap-5 pt-2 pb-1">
            <div className="flex flex-wrap items-center justify-center gap-3 sm:gap-5 bg-white/92 backdrop-blur-[2px] border-2 border-black px-4 py-2.5 shadow-[4px_4px_0px_#000]">
              <MicroInkKnob
                label="INK"
                value={params.ink}
                min={0}
                max={100}
                step={1}
                defaultValue={DEFAULT_PARAMS.ink}
                unit="%"
                onChange={(v) => updateParam('ink', v)}
                disabled={params.bypass}
              />
              <MicroInkKnob
                label="BITS"
                value={params.bits}
                min={2}
                max={16}
                step={0.5}
                defaultValue={DEFAULT_PARAMS.bits}
                unit="b"
                onChange={(v) => updateParam('bits', v)}
                disabled={params.bypass}
              />
              <MicroInkKnob
                label="RATE"
                value={params.rate}
                min={0}
                max={100}
                step={1}
                defaultValue={DEFAULT_PARAMS.rate}
                unit="%"
                onChange={(v) => updateParam('rate', v)}
                disabled={params.bypass}
              />
              <MicroInkKnob
                label="TONE"
                value={params.tone}
                min={-100}
                max={100}
                step={2}
                defaultValue={DEFAULT_PARAMS.tone}
                formatValue={(v) => (v > 0 ? `+${Math.round(v)}` : `${Math.round(v)}`)}
                onChange={(v) => updateParam('tone', v)}
                disabled={params.bypass}
              />
              <MicroInkKnob
                label="MIX"
                value={params.mix}
                min={0}
                max={100}
                step={1}
                defaultValue={DEFAULT_PARAMS.mix}
                unit="%"
                onChange={(v) => updateParam('mix', v)}
                disabled={params.bypass}
              />
              <MicroInkKnob
                label="OUT"
                value={params.output}
                min={-24}
                max={12}
                step={0.5}
                defaultValue={DEFAULT_PARAMS.output}
                formatValue={(v) => `${v > 0 ? '+' : ''}${v.toFixed(1)}dB`}
                onChange={(v) => updateParam('output', v)}
                disabled={params.bypass}
              />
            </div>
          </section>
        </div>

        {/* Drag-and-Drop Overlay */}
        {dragOver && (
          <div className="absolute inset-0 z-30 bg-white/90 border-4 border-dashed border-black flex items-center justify-center">
            <div className="bg-black text-white px-6 py-3 font-display text-lg tracking-widest uppercase">
              DROP AUDIO FILE TO CRUSH
            </div>
          </div>
        )}
      </main>

      {/* External Studio Transport & Audio I/O Dock */}
      <footer className="w-full max-w-[960px] bg-[#16161a] text-white border border-neutral-800 px-4 py-3 flex flex-wrap items-center justify-between gap-3">
        {/* Left: Play/Stop + Built-In Loop Selector */}
        <div className="flex flex-wrap items-center gap-2">
          <button
            type="button"
            onClick={() => void handleTogglePlay()}
            className={`flex items-center gap-2 px-4 py-2 font-mono-tech text-xs font-bold uppercase tracking-wider border transition-colors cursor-pointer ${
              isPlaying
                ? 'bg-white text-black border-white hover:bg-neutral-200'
                : 'bg-black text-white border-neutral-600 hover:border-white'
            }`}
          >
            {isPlaying ? (
              <>
                <Square className="w-3.5 h-3.5 fill-current" />
                STOP
              </>
            ) : (
              <>
                <Play className="w-3.5 h-3.5 fill-current" />
                PLAY
              </>
            )}
          </button>

          <div className="flex flex-wrap items-center gap-1 bg-black/50 p-1 border border-neutral-800">
            {BUILT_IN_LOOPS.map((loop) => {
              const active = sourceMode === 'loop' && activeLoop === loop.id;
              return (
                <button
                  key={loop.id}
                  type="button"
                  onClick={() => void handleSelectLoop(loop.id)}
                  className={`px-2.5 py-1 font-mono-tech text-[11px] font-semibold uppercase tracking-wide transition-colors cursor-pointer ${
                    active
                      ? 'bg-white text-black'
                      : 'text-neutral-300 hover:text-white hover:bg-neutral-800'
                  }`}
                >
                  {loop.label}
                </button>
              );
            })}
          </div>
        </div>

        {/* Right: Upload File, Mic In, Export WAV */}
        <div className="flex flex-wrap items-center gap-2">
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
            className={`flex items-center gap-1.5 px-3 py-2 font-mono-tech text-xs font-semibold uppercase border transition-colors cursor-pointer ${
              sourceMode === 'file'
                ? 'bg-white text-black border-white'
                : 'bg-transparent text-neutral-200 border-neutral-700 hover:border-white'
            }`}
            title="Upload or drop a WAV/MP3/OGG audio file"
          >
            <Upload className="w-3.5 h-3.5" />
            <span className="max-w-[140px] truncate">
              {sourceMode === 'file' && uploadedFileName
                ? uploadedFileName
                : 'LOAD AUDIO'}
            </span>
          </button>

          <button
            type="button"
            onClick={() => void handleToggleMic()}
            className={`flex items-center gap-1.5 px-3 py-2 font-mono-tech text-xs font-semibold uppercase border transition-colors cursor-pointer ${
              sourceMode === 'mic' && isPlaying
                ? 'bg-white text-black border-white'
                : 'bg-transparent text-neutral-200 border-neutral-700 hover:border-white'
            }`}
            title="Process live microphone or line input"
          >
            {sourceMode === 'mic' && isPlaying ? (
              <Mic className="w-3.5 h-3.5" />
            ) : (
              <MicOff className="w-3.5 h-3.5" />
            )}
            LIVE MIC
          </button>

          <button
            type="button"
            disabled={isExporting || sourceMode === 'mic'}
            onClick={() => void handleExportWav()}
            className="flex items-center gap-1.5 px-3 py-2 font-mono-tech text-xs font-bold uppercase bg-white text-black border border-white hover:bg-neutral-200 disabled:opacity-40 disabled:cursor-not-allowed cursor-pointer"
            title="Render current audio through INKRUSH and download WAV"
          >
            <Download className="w-3.5 h-3.5" />
            {isExporting ? 'RENDERING...' : 'EXPORT WAV'}
          </button>
        </div>

        {errorMsg && (
          <div className="w-full font-mono-tech text-xs text-red-400 border-t border-neutral-800 pt-2">
            {errorMsg}
          </div>
        )}
      </footer>
    </div>
  );
}

export default App;
