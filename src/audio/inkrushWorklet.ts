export interface InkrushParams {
  crush: number; // 0..100 master macro
  ink: number; // 0..100 saturation & wavefold drive
  bits: number; // 2..16 bit depth
  rate: number; // 0..100 downsample intensity (0 = native 48k, 100 = ~600Hz)
  tone: number; // -100..100 dark to bright tilt
  mix: number; // 0..100 dry/wet %
  output: number; // -24..12 dB
  bypass: boolean;
}

export const DEFAULT_PARAMS: InkrushParams = {
  crush: 38,
  ink: 42,
  bits: 10,
  rate: 18,
  tone: 10,
  mix: 100,
  output: 0,
  bypass: false,
};

export interface InkrushPreset {
  id: string;
  name: string;
  phaseHint: 1 | 2 | 3 | 4;
  params: InkrushParams;
}

export const INKRUSH_PRESETS: InkrushPreset[] = [
  {
    id: 'warm-ink',
    name: '01 / CLEAN INK',
    phaseHint: 1,
    params: {
      crush: 16,
      ink: 24,
      bits: 16,
      rate: 0,
      tone: -8,
      mix: 80,
      output: 0,
      bypass: false,
    },
  },
  {
    id: 'street-grin',
    name: '02 / STREET GRIN',
    phaseHint: 2,
    params: {
      crush: 42,
      ink: 48,
      bits: 10,
      rate: 22,
      tone: 12,
      mix: 100,
      output: -1.5,
      bypass: false,
    },
  },
  {
    id: 'lofi-manga',
    name: '03 / LO-FI MANGA',
    phaseHint: 2,
    params: {
      crush: 50,
      ink: 35,
      bits: 6.5,
      rate: 48,
      tone: -28,
      mix: 92,
      output: -1,
      bypass: false,
    },
  },
  {
    id: 'manic-shred',
    name: '04 / MANIC SHRED',
    phaseHint: 3,
    params: {
      crush: 72,
      ink: 78,
      bits: 7.5,
      rate: 36,
      tone: 34,
      mix: 100,
      output: -3.5,
      bypass: false,
    },
  },
  {
    id: 'ink-overload',
    name: '05 / INK OVERLOAD',
    phaseHint: 4,
    params: {
      crush: 96,
      ink: 95,
      bits: 4,
      rate: 64,
      tone: 22,
      mix: 100,
      output: -5,
      bypass: false,
    },
  },
  {
    id: '8bit-kaiju',
    name: '06 / 8-BIT KAIJU',
    phaseHint: 4,
    params: {
      crush: 88,
      ink: 60,
      bits: 3,
      rate: 76,
      tone: -10,
      mix: 100,
      output: -4,
      bypass: false,
    },
  },
];

/**
 * Self-contained AudioWorkletProcessor code executed on the Web Audio thread.
 * Replicates C++ sample-by-sample JUCE PluginProcessor::processBlock logic.
 */
export const INKRUSH_WORKLET_CODE = `
class InkrushProcessor extends AudioWorkletProcessor {
  static get parameterDescriptors() {
    return [
      { name: 'crush', defaultValue: 38, minValue: 0, maxValue: 100, automationRate: 'k-rate' },
      { name: 'ink', defaultValue: 42, minValue: 0, maxValue: 100, automationRate: 'k-rate' },
      { name: 'bits', defaultValue: 10, minValue: 2, maxValue: 16, automationRate: 'k-rate' },
      { name: 'rate', defaultValue: 18, minValue: 0, maxValue: 100, automationRate: 'k-rate' },
      { name: 'tone', defaultValue: 10, minValue: -100, maxValue: 100, automationRate: 'k-rate' },
      { name: 'mix', defaultValue: 100, minValue: 0, maxValue: 100, automationRate: 'k-rate' },
      { name: 'output', defaultValue: 0, minValue: -24, maxValue: 12, automationRate: 'k-rate' },
      { name: 'bypass', defaultValue: 0, minValue: 0, maxValue: 1, automationRate: 'k-rate' },
    ];
  }

  constructor() {
    super();
    this.maxChannels = 2;
    this.holdSample = new Float32Array(this.maxChannels);
    this.ratePhase = new Float32Array(this.maxChannels);
    this.dcPrevIn = new Float32Array(this.maxChannels);
    this.dcPrevOut = new Float32Array(this.maxChannels);
    this.lpState = new Float32Array(this.maxChannels);
    this.hpState = new Float32Array(this.maxChannels);
    this.smoothMix = 1.0;
    this.smoothBypass = 0.0;
    this.frameCounter = 0;
  }

  process(inputs, outputs, parameters) {
    const input = inputs[0];
    const output = outputs[0];
    if (!output || output.length === 0) return true;

    const crush = parameters.crush[0] / 100;
    const ink = parameters.ink[0] / 100;
    const bits = parameters.bits[0];
    const rateNorm = parameters.rate[0] / 100;
    const toneNorm = parameters.tone[0] / 100;
    const mixTarget = parameters.mix[0] / 100;
    const outDb = parameters.output[0];
    const bypassTarget = parameters.bypass[0] >= 0.5 ? 1.0 : 0.0;

    const outGain = Math.pow(10, outDb / 20);

    // Combine master crush macro with dedicated ink drive
    const totalDrive = 1.0 + Math.pow(ink * 0.7 + crush * 0.65, 1.6) * 22.0;
    const foldMix = Math.max(0, Math.min(1, (crush * 0.65 + ink * 0.35 - 0.35) * 1.4));

    // Continuous bit reduction step
    const effectiveBits = Math.max(2.0, Math.min(16.0, bits - crush * 1.5));
    const quantLevels = Math.pow(2.0, effectiveBits - 1.0);
    const invQuantLevels = 1.0 / quantLevels;

    // Sample-rate crush step (1.0 = full rate, down to ~0.015 = ~720Hz)
    const rateAmount = Math.max(0, Math.min(0.985, rateNorm * 0.88 + crush * 0.12));
    const rateStep = Math.max(0.014, Math.pow(1.0 - rateAmount, 2.2));

    // Tone filter coefficients
    const lpCutoff = toneNorm < 0
      ? 0.06 + (1.0 + toneNorm) * 0.88
      : 0.94;
    const hpCutoff = toneNorm > 0
      ? 0.002 + toneNorm * 0.14
      : 0.002;

    const numChannels = Math.min(output.length, this.maxChannels);
    const blockSize = output[0].length;

    let rmsAcc = 0;
    let peakVal = 0;

    for (let ch = 0; ch < numChannels; ch++) {
      const inCh = input && input[ch] ? input[ch] : (input && input[0] ? input[0] : null);
      const outCh = output[ch];
      if (!inCh) {
        outCh.fill(0);
        continue;
      }

      let hold = this.holdSample[ch];
      let phase = this.ratePhase[ch];
      let dcX1 = this.dcPrevIn[ch];
      let dcY1 = this.dcPrevOut[ch];
      let lp = this.lpState[ch];
      let hp = this.hpState[ch];

      for (let i = 0; i < blockSize; i++) {
        const dry = inCh[i];

        // Smooth parameter transitions to eliminate zipper noise
        if (ch === 0) {
          this.smoothMix += (mixTarget - this.smoothMix) * 0.01;
          this.smoothBypass += (bypassTarget - this.smoothBypass) * 0.01;
        }

        // 1. Sample-and-hold downsample
        phase += rateStep;
        if (phase >= 1.0) {
          phase -= 1.0;
          hold = dry;
        }
        let x = hold;

        // 2. Asymmetric ink saturation + wavefolder
        const bias = 0.12 * (ink + crush * 0.5);
        const driven = x * totalDrive + bias;
        let sat = Math.tanh(driven) - Math.tanh(bias);
        // Normalize perceived level slightly
        sat *= 1.0 / Math.max(0.45, Math.tanh(totalDrive * 0.45));

        if (foldMix > 0.001) {
          const folded = Math.sin(x * (2.2 + totalDrive * 0.55));
          sat = sat * (1.0 - foldMix * 0.55) + folded * (foldMix * 0.65);
        }

        // 3. Bit depth quantization
        if (effectiveBits < 15.8) {
          sat = Math.round(sat * quantLevels) * invQuantLevels;
        }

        // 4. DC Blocker
        const dcOut = sat - dcX1 + 0.995 * dcY1;
        dcX1 = sat;
        dcY1 = dcOut;

        // 5. Tone shaping (LP + subtle HP presence)
        lp += lpCutoff * (dcOut - lp);
        hp += hpCutoff * (lp - hp);
        let wet = toneNorm > 0
          ? lp + (lp - hp) * (toneNorm * 0.55)
          : lp;

        // 6. Output gain + soft safety ceiling
        wet = Math.tanh(wet * outGain * 0.92);

        // 7. Mix & Bypass blend
        const blended = dry * (1.0 - this.smoothMix) + wet * this.smoothMix;
        const finalSample = blended * (1.0 - this.smoothBypass) + dry * this.smoothBypass;
        outCh[i] = finalSample;

        const absVal = Math.abs(finalSample);
        rmsAcc += finalSample * finalSample;
        if (absVal > peakVal) peakVal = absVal;
      }

      this.holdSample[ch] = hold;
      this.ratePhase[ch] = phase;
      this.dcPrevIn[ch] = dcX1;
      this.dcPrevOut[ch] = dcY1;
      this.lpState[ch] = lp;
      this.hpState[ch] = hp;
    }

    this.frameCounter++;
    if (this.frameCounter % 3 === 0) {
      const rms = Math.sqrt(rmsAcc / Math.max(1, blockSize * numChannels));
      this.port.postMessage({ rms, peak: peakVal });
    }

    return true;
  }
}

registerProcessor('inkrush-processor', InkrushProcessor);
`;
