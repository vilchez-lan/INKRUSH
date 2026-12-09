export interface InkrushParams {
  crush: number; // 0..100
  bits: number;  // 2..16 (displayed 0..100% or bits)
  mix: number;   // 0..100
  bypass: boolean;
}

export const DEFAULT_PARAMS: InkrushParams = {
  crush: 35,
  bits: 10,
  mix: 100,
  bypass: false,
};

export interface InkrushPreset {
  id: string;
  name: string;
  params: InkrushParams;
}

export const INKRUSH_PRESETS: InkrushPreset[] = [
  {
    id: 'preset-init',
    name: 'PRESET',
    params: { crush: 35, bits: 10, mix: 100, bypass: false },
  },
  {
    id: 'clean-ink',
    name: 'CLEAN INK',
    params: { crush: 15, bits: 16, mix: 85, bypass: false },
  },
  {
    id: 'street-grin',
    name: 'STREET GRIN',
    params: { crush: 45, bits: 10, mix: 100, bypass: false },
  },
  {
    id: 'manic-shred',
    name: 'MANIC SHRED',
    params: { crush: 72, bits: 7, mix: 100, bypass: false },
  },
  {
    id: 'ink-overload',
    name: 'INK OVERLOAD',
    params: { crush: 95, bits: 4, mix: 100, bypass: false },
  },
];

/**
 * Self-contained AudioWorkletProcessor code matching PluginProcessor.cpp DSP + INT/OUT dB meters.
 */
export const INKRUSH_WORKLET_CODE = `
class InkrushProcessor extends AudioWorkletProcessor {
  static get parameterDescriptors() {
    return [
      { name: 'crush', defaultValue: 35, minValue: 0, maxValue: 100, automationRate: 'k-rate' },
      { name: 'bits', defaultValue: 10, minValue: 2, maxValue: 16, automationRate: 'k-rate' },
      { name: 'mix', defaultValue: 100, minValue: 0, maxValue: 100, automationRate: 'k-rate' },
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
    this.smoothCrush = 0.35;
    this.smoothBits = 10.0;
    this.smoothMix = 1.0;
    this.smoothBypass = 0.0;
    this.smoothedInDb = -24.0;
    this.smoothedOutDb = -24.0;
    this.frameCounter = 0;
  }

  process(inputs, outputs, parameters) {
    const input = inputs[0];
    const output = outputs[0];
    if (!output || output.length === 0) return true;

    const crushTarget = parameters.crush[0] / 100;
    const bitsTarget = parameters.bits[0];
    const mixTarget = parameters.mix[0] / 100;
    const bypassTarget = parameters.bypass[0] >= 0.5 ? 1.0 : 0.0;

    const numChannels = Math.min(output.length, this.maxChannels);
    const blockSize = output[0].length;

    let maxInPeak = 0.0;
    let maxOutPeak = 0.0;

    for (let i = 0; i < blockSize; i++) {
      this.smoothCrush += (crushTarget - this.smoothCrush) * 0.015;
      this.smoothBits += (bitsTarget - this.smoothBits) * 0.015;
      this.smoothMix += (mixTarget - this.smoothMix) * 0.015;
      this.smoothBypass += (bypassTarget - this.smoothBypass) * 0.02;

      const crush = this.smoothCrush;
      const bits = this.smoothBits;
      const mix = this.smoothMix;

      const drive = 1.0 + Math.pow(crush, 1.5) * 20.0;
      const foldMix = Math.max(0.0, Math.min(1.0, (crush - 0.35) * 1.45));
      const rateStep = Math.max(0.04, 1.0 - Math.pow(crush, 1.8) * 0.85);
      const quantStep = Math.pow(2.0, Math.max(2.0, Math.min(16.0, bits)) - 1.0);

      for (let ch = 0; ch < numChannels; ch++) {
        const inCh = input && input[ch] ? input[ch] : (input && input[0] ? input[0] : null);
        const outCh = output[ch];
        if (!inCh) {
          outCh[i] = 0;
          continue;
        }

        const dry = inCh[i];
        const absIn = Math.abs(dry);
        if (absIn > maxInPeak) maxInPeak = absIn;

        this.ratePhase[ch] += rateStep;
        if (this.ratePhase[ch] >= 1.0) {
          this.ratePhase[ch] -= 1.0;
          this.holdSample[ch] = dry;
        }
        const held = this.holdSample[ch];

        const bias = 0.12 * crush;
        let sat = Math.tanh(held * drive + bias) - Math.tanh(bias);
        sat /= Math.max(0.45, Math.tanh(drive * 0.45));

        if (foldMix > 0.001) {
          const folded = Math.sin(held * (2.2 + drive * 0.5));
          sat = sat * (1.0 - foldMix * 0.55) + folded * (foldMix * 0.65);
        }

        if (bits < 15.8) {
          sat = Math.round(sat * quantStep) / quantStep;
        }

        const dcOut = sat - this.dcPrevIn[ch] + 0.995 * this.dcPrevOut[ch];
        this.dcPrevIn[ch] = sat;
        this.dcPrevOut[ch] = dcOut;

        const wet = Math.tanh(dcOut * 0.94);
        const processed = dry * (1.0 - mix) + wet * mix;
        const finalSample = processed * (1.0 - this.smoothBypass) + dry * this.smoothBypass;
        outCh[i] = finalSample;

        const absOut = Math.abs(finalSample);
        if (absOut > maxOutPeak) maxOutPeak = absOut;
      }
    }

    const rawInDb = maxInPeak > 1e-5
      ? Math.max(-24.0, Math.min(0.0, 20.0 * Math.log10(maxInPeak)))
      : -24.0;
    const rawOutDb = maxOutPeak > 1e-5
      ? Math.max(-24.0, Math.min(0.0, 20.0 * Math.log10(maxOutPeak)))
      : -24.0;

    this.smoothedInDb = rawInDb > this.smoothedInDb
      ? rawInDb
      : (this.smoothedInDb * 0.85 + rawInDb * 0.15);
    this.smoothedOutDb = rawOutDb > this.smoothedOutDb
      ? rawOutDb
      : (this.smoothedOutDb * 0.85 + rawOutDb * 0.15);

    this.frameCounter++;
    if (this.frameCounter % 4 === 0) {
      this.port.postMessage({
        inputDb: this.smoothedInDb,
        outputDb: this.smoothedOutDb,
      });
    }

    return true;
  }
}

registerProcessor('inkrush-processor', InkrushProcessor);
`;
