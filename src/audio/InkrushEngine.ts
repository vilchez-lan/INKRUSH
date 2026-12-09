import {
  BuiltInLoopId,
  renderBuiltInLoop,
} from './builtInLoops';
import {
  DEFAULT_PARAMS,
  INKRUSH_WORKLET_CODE,
  InkrushParams,
} from './inkrushWorklet';

export type SourceMode = 'loop' | 'file' | 'mic';

export interface MeterReading {
  inputDb: number;  // -24..0
  outputDb: number; // -24..0
}

export class InkrushEngine {
  private ctx: AudioContext | null = null;
  private workletNode: AudioWorkletNode | null = null;
  private sourceGain: GainNode | null = null;

  private bufferSource: AudioBufferSourceNode | null = null;
  private micStream: MediaStream | null = null;
  private micSource: MediaStreamAudioSourceNode | null = null;

  private loopCache = new Map<BuiltInLoopId, AudioBuffer>();
  private customBuffer: AudioBuffer | null = null;
  private activeLoopId: BuiltInLoopId = '808-break';
  private sourceMode: SourceMode = 'loop';
  private params: InkrushParams = { ...DEFAULT_PARAMS };

  private workletBlobUrl: string | null = null;
  private onMeterCallback: ((meter: MeterReading) => void) | null = null;

  public setMeterCallback(cb: ((meter: MeterReading) => void) | null): void {
    this.onMeterCallback = cb;
  }

  public async ensureContext(): Promise<AudioContext> {
    if (this.ctx) {
      if (this.ctx.state === 'suspended') {
        await this.ctx.resume();
      }
      return this.ctx;
    }

    const ctx = new AudioContext({ latencyHint: 'interactive' });
    if (!this.workletBlobUrl) {
      const blob = new Blob([INKRUSH_WORKLET_CODE], { type: 'application/javascript' });
      this.workletBlobUrl = URL.createObjectURL(blob);
    }

    await ctx.audioWorklet.addModule(this.workletBlobUrl);

    const workletNode = new AudioWorkletNode(ctx, 'inkrush-processor', {
      numberOfInputs: 1,
      numberOfOutputs: 1,
      outputChannelCount: [2],
    });

    workletNode.port.onmessage = (event) => {
      if (this.onMeterCallback && event.data) {
        this.onMeterCallback(event.data as MeterReading);
      }
    };

    const sourceGain = ctx.createGain();
    sourceGain.gain.value = 1;

    sourceGain.connect(workletNode);
    workletNode.connect(ctx.destination);

    this.ctx = ctx;
    this.workletNode = workletNode;
    this.sourceGain = sourceGain;

    this.applyParams(this.params);
    return ctx;
  }

  public applyParams(next: InkrushParams): void {
    this.params = { ...next };
    if (!this.workletNode || !this.ctx) return;

    const now = this.ctx.currentTime;
    const setParam = (name: string, val: number) => {
      const p = this.workletNode?.parameters.get(name);
      if (p) {
        p.setValueAtTime(val, now);
      }
    };

    setParam('crush', next.crush);
    setParam('bits', next.bits);
    setParam('mix', next.mix);
    setParam('bypass', next.bypass ? 1 : 0);
  }

  public async playLoop(loopId: BuiltInLoopId): Promise<void> {
    this.activeLoopId = loopId;
    this.sourceMode = 'loop';
    const ctx = await this.ensureContext();
    this.stopCurrentSource();

    let buf = this.loopCache.get(loopId);
    if (!buf) {
      buf = await renderBuiltInLoop(loopId, ctx.sampleRate);
      this.loopCache.set(loopId, buf);
    }

    this.startBufferLoop(ctx, buf);
  }

  public async loadAudioFile(file: File): Promise<{ name: string; duration: number }> {
    const ctx = await this.ensureContext();
    const arrayBuffer = await file.arrayBuffer();
    const decoded = await ctx.decodeAudioData(arrayBuffer);
    this.customBuffer = decoded;
    this.sourceMode = 'file';
    this.stopCurrentSource();
    this.startBufferLoop(ctx, decoded);
    return { name: file.name, duration: decoded.duration };
  }

  public async playCurrentSource(): Promise<void> {
    const ctx = await this.ensureContext();
    if (this.sourceMode === 'mic') {
      await this.enableMic();
      return;
    }

    this.stopCurrentSource();
    if (this.sourceMode === 'file' && this.customBuffer) {
      this.startBufferLoop(ctx, this.customBuffer);
      return;
    }

    await this.playLoop(this.activeLoopId);
  }

  public async enableMic(): Promise<void> {
    const ctx = await this.ensureContext();
    this.stopCurrentSource();
    this.sourceMode = 'mic';

    const stream = await navigator.mediaDevices.getUserMedia({
      audio: {
        echoCancellation: false,
        noiseSuppression: false,
        autoGainControl: false,
      },
    });

    const micSource = ctx.createMediaStreamSource(stream);
    if (this.sourceGain) {
      micSource.connect(this.sourceGain);
    }

    this.micStream = stream;
    this.micSource = micSource;
  }

  public stop(): void {
    this.stopCurrentSource();
    if (this.onMeterCallback) {
      this.onMeterCallback({ inputDb: -24, outputDb: -24 });
    }
  }

  private startBufferLoop(ctx: AudioContext, buf: AudioBuffer): void {
    if (!this.sourceGain) return;
    const src = ctx.createBufferSource();
    src.buffer = buf;
    src.loop = true;
    src.connect(this.sourceGain);
    src.start(0);
    this.bufferSource = src;
  }

  private stopCurrentSource(): void {
    if (this.bufferSource) {
      try {
        this.bufferSource.stop();
        this.bufferSource.disconnect();
      } catch {
        // Already stopped
      }
      this.bufferSource = null;
    }
    if (this.micSource) {
      try {
        this.micSource.disconnect();
      } catch {
        // Ignore
      }
      this.micSource = null;
    }
    if (this.micStream) {
      this.micStream.getTracks().forEach((t) => t.stop());
      this.micStream = null;
    }
  }

  public dispose(): void {
    this.stop();
    if (this.ctx) {
      this.ctx.close().catch(() => {});
      this.ctx = null;
    }
    if (this.workletBlobUrl) {
      URL.revokeObjectURL(this.workletBlobUrl);
      this.workletBlobUrl = null;
    }
  }
}
