import {
  BuiltInLoopId,
  renderBuiltInLoop,
} from './builtInLoops';
import {
  DEFAULT_PARAMS,
  INKRUSH_WORKLET_CODE,
  InkrushParams,
} from './inkrushWorklet';
import { audioBufferToWavBlob } from './wavEncoder';

export type SourceMode = 'loop' | 'file' | 'mic';

export interface MeterReading {
  rms: number;
  peak: number;
}

export class InkrushEngine {
  private ctx: AudioContext | null = null;
  private workletNode: AudioWorkletNode | null = null;
  private analyser: AnalyserNode | null = null;
  private sourceGain: GainNode | null = null;

  private bufferSource: AudioBufferSourceNode | null = null;
  private micStream: MediaStream | null = null;
  private micSource: MediaStreamAudioSourceNode | null = null;

  private loopCache = new Map<BuiltInLoopId, AudioBuffer>();
  private customBuffer: AudioBuffer | null = null;
  private activeLoopId: BuiltInLoopId = '808-break';
  private sourceMode: SourceMode = 'loop';
  private playing = false;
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

    const analyser = ctx.createAnalyser();
    analyser.fftSize = 1024;
    analyser.smoothingTimeConstant = 0.72;

    sourceGain.connect(workletNode);
    workletNode.connect(analyser);
    analyser.connect(ctx.destination);

    this.ctx = ctx;
    this.workletNode = workletNode;
    this.sourceGain = sourceGain;
    this.analyser = analyser;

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
    setParam('ink', next.ink);
    setParam('bits', next.bits);
    setParam('rate', next.rate);
    setParam('tone', next.tone);
    setParam('mix', next.mix);
    setParam('output', next.output);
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
    this.playing = true;
  }

  public stop(): void {
    this.stopCurrentSource();
    this.playing = false;
    if (this.onMeterCallback) {
      this.onMeterCallback({ rms: 0, peak: 0 });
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
    this.playing = true;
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

  public getTimeDomainData(target: Uint8Array<ArrayBuffer>): boolean {
    if (!this.analyser || !this.playing) return false;
    this.analyser.getByteTimeDomainData(target);
    return true;
  }

  public getFrequencyData(target: Uint8Array<ArrayBuffer>): boolean {
    if (!this.analyser || !this.playing) return false;
    this.analyser.getByteFrequencyData(target);
    return true;
  }

  public isPlaying(): boolean {
    return this.playing;
  }

  public async exportProcessedWav(): Promise<{ blob: Blob; filename: string }> {
    let sourceBuf: AudioBuffer | undefined;
    let baseName = 'inkrush-export';

    if (this.sourceMode === 'file' && this.customBuffer) {
      sourceBuf = this.customBuffer;
      baseName = 'inkrush-custom';
    } else {
      const rate = this.ctx?.sampleRate ?? 48000;
      sourceBuf = this.loopCache.get(this.activeLoopId);
      if (!sourceBuf) {
        sourceBuf = await renderBuiltInLoop(this.activeLoopId, rate);
        this.loopCache.set(this.activeLoopId, sourceBuf);
      }
      baseName = `inkrush-${this.activeLoopId}`;
    }

    const offline = new OfflineAudioContext(
      Math.min(2, sourceBuf.numberOfChannels),
      sourceBuf.length,
      sourceBuf.sampleRate,
    );

    if (!this.workletBlobUrl) {
      const blob = new Blob([INKRUSH_WORKLET_CODE], { type: 'application/javascript' });
      this.workletBlobUrl = URL.createObjectURL(blob);
    }

    await offline.audioWorklet.addModule(this.workletBlobUrl);
    const node = new AudioWorkletNode(offline, 'inkrush-processor', {
      numberOfInputs: 1,
      numberOfOutputs: 1,
      outputChannelCount: [Math.min(2, sourceBuf.numberOfChannels)],
    });

    const p = this.params;
    node.parameters.get('crush')?.setValueAtTime(p.crush, 0);
    node.parameters.get('ink')?.setValueAtTime(p.ink, 0);
    node.parameters.get('bits')?.setValueAtTime(p.bits, 0);
    node.parameters.get('rate')?.setValueAtTime(p.rate, 0);
    node.parameters.get('tone')?.setValueAtTime(p.tone, 0);
    node.parameters.get('mix')?.setValueAtTime(p.mix, 0);
    node.parameters.get('output')?.setValueAtTime(p.output, 0);
    node.parameters.get('bypass')?.setValueAtTime(p.bypass ? 1 : 0, 0);

    const src = offline.createBufferSource();
    src.buffer = sourceBuf;
    src.connect(node);
    node.connect(offline.destination);
    src.start(0);

    const rendered = await offline.startRendering();
    const blob = audioBufferToWavBlob(rendered);
    return { blob, filename: `${baseName}-crushed.wav` };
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
