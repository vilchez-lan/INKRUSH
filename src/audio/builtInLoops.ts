export type BuiltInLoopId = '808-break' | 'acid-bass' | 'power-riff' | 'synth-pad';

export interface BuiltInLoopMeta {
  id: BuiltInLoopId;
  label: string;
  bpm: number;
}

export const BUILT_IN_LOOPS: BuiltInLoopMeta[] = [
  { id: '808-break', label: '808 BREAK', bpm: 120 },
  { id: 'acid-bass', label: 'ACID 303', bpm: 128 },
  { id: 'power-riff', label: 'POWER RIFF', bpm: 110 },
  { id: 'synth-pad', label: 'DARK CHORDS', bpm: 95 },
];

/**
 * Renders clean, punchy, zero-dependency studio test loops directly into AudioBuffers
 * using OfflineAudioContext so INKRUSH works immediately offline.
 */
export async function renderBuiltInLoop(
  loopId: BuiltInLoopId,
  sampleRate = 48000,
): Promise<AudioBuffer> {
  const meta = BUILT_IN_LOOPS.find((l) => l.id === loopId) ?? BUILT_IN_LOOPS[0];
  const beatSec = 60 / meta.bpm;
  const bars = 2;
  const duration = beatSec * 4 * bars;
  const offline = new OfflineAudioContext(2, Math.floor(sampleRate * duration), sampleRate);

  if (loopId === '808-break') {
    const stepSec = beatSec / 4; // 16th notes (32 steps)
    const kickSteps = [0, 6, 10, 16, 22, 24, 28];
    const snareSteps = [4, 12, 20, 28];
    const hatSteps = [0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 31];

    for (const step of kickSteps) {
      const t = step * stepSec;
      const osc = offline.createOscillator();
      const gain = offline.createGain();
      osc.type = 'sine';
      osc.frequency.setValueAtTime(145, t);
      osc.frequency.exponentialRampToValueAtTime(42, t + 0.14);
      gain.gain.setValueAtTime(0.95, t);
      gain.gain.exponentialRampToValueAtTime(0.001, t + 0.34);
      osc.connect(gain).connect(offline.destination);
      osc.start(t);
      osc.stop(t + 0.36);
    }

    // Noise buffer for snare & hats
    const noiseLen = Math.floor(sampleRate * 0.25);
    const noiseBuf = offline.createBuffer(1, noiseLen, sampleRate);
    const data = noiseBuf.getChannelData(0);
    for (let i = 0; i < noiseLen; i++) data[i] = Math.random() * 2 - 1;

    for (const step of snareSteps) {
      const t = step * stepSec;
      const noise = offline.createBufferSource();
      noise.buffer = noiseBuf;
      const filter = offline.createBiquadFilter();
      filter.type = 'bandpass';
      filter.frequency.value = 1800;
      const ng = offline.createGain();
      ng.gain.setValueAtTime(0.5, t);
      ng.gain.exponentialRampToValueAtTime(0.001, t + 0.18);
      noise.connect(filter).connect(ng).connect(offline.destination);
      noise.start(t);

      const body = offline.createOscillator();
      const bg = offline.createGain();
      body.type = 'triangle';
      body.frequency.setValueAtTime(210, t);
      body.frequency.exponentialRampToValueAtTime(115, t + 0.08);
      bg.gain.setValueAtTime(0.5, t);
      bg.gain.exponentialRampToValueAtTime(0.001, t + 0.12);
      body.connect(bg).connect(offline.destination);
      body.start(t);
      body.stop(t + 0.14);
    }

    for (const step of hatSteps) {
      const t = step * stepSec;
      const noise = offline.createBufferSource();
      noise.buffer = noiseBuf;
      const hp = offline.createBiquadFilter();
      hp.type = 'highpass';
      hp.frequency.value = 7200;
      const hg = offline.createGain();
      hg.gain.setValueAtTime(step % 4 === 2 ? 0.22 : 0.12, t);
      hg.gain.exponentialRampToValueAtTime(0.001, t + 0.055);
      noise.connect(hp).connect(hg).connect(offline.destination);
      noise.start(t);
    }
  } else if (loopId === 'acid-bass') {
    const stepSec = beatSec / 4;
    const notes = [
      55, 55, 110, 55, 65.41, 55, 82.41, 73.42,
      55, 55, 110, 98, 65.41, 82.41, 73.42, 61.74,
      55, 55, 110, 55, 65.41, 55, 130.81, 110,
      55, 73.42, 82.41, 98, 110, 82.41, 65.41, 55,
    ];
    notes.forEach((freq, idx) => {
      const t = idx * stepSec;
      const osc = offline.createOscillator();
      osc.type = 'sawtooth';
      osc.frequency.setValueAtTime(freq, t);

      const filter = offline.createBiquadFilter();
      filter.type = 'lowpass';
      filter.Q.value = 9.5;
      const accent = idx % 4 === 2 || idx % 7 === 0;
      filter.frequency.setValueAtTime(accent ? 2600 : 1100, t);
      filter.frequency.exponentialRampToValueAtTime(180, t + stepSec * 0.85);

      const gain = offline.createGain();
      gain.gain.setValueAtTime(accent ? 0.65 : 0.45, t);
      gain.gain.exponentialRampToValueAtTime(0.001, t + stepSec * 0.9);

      osc.connect(filter).connect(gain).connect(offline.destination);
      osc.start(t);
      osc.stop(t + stepSec * 0.92);
    });
  } else if (loopId === 'power-riff') {
    const stepSec = beatSec / 2; // 8th notes (16 steps)
    const roots = [82.41, 82.41, 0, 98.0, 110.0, 0, 98.0, 82.41, 82.41, 82.41, 0, 123.47, 110.0, 98.0, 73.42, 82.41];
    roots.forEach((root, idx) => {
      if (!root) return;
      const t = idx * stepSec;
      const freqs = [root, root * 1.498, root * 2];
      freqs.forEach((f, voice) => {
        const osc = offline.createOscillator();
        osc.type = voice === 0 ? 'sawtooth' : 'triangle';
        osc.frequency.setValueAtTime(f, t);
        const lp = offline.createBiquadFilter();
        lp.type = 'lowpass';
        lp.frequency.setValueAtTime(2400, t);
        lp.frequency.exponentialRampToValueAtTime(520, t + stepSec * 0.85);
        const gain = offline.createGain();
        gain.gain.setValueAtTime(0.24, t);
        gain.gain.exponentialRampToValueAtTime(0.001, t + stepSec * 0.9);
        osc.connect(lp).connect(gain).connect(offline.destination);
        osc.start(t);
        osc.stop(t + stepSec * 0.95);
      });
    });
  } else {
    // Dark Chords
    const chords = [
      [130.81, 155.56, 196.0, 233.08], // Cm7
      [116.54, 146.83, 174.61, 207.65], // Bbmaj7-ish
      [103.83, 130.81, 155.56, 196.0], // Abmaj7
      [98.0, 123.47, 146.83, 185.0], // G7/B
    ];
    const barSec = beatSec * 2;
    chords.forEach((chord, idx) => {
      const t = idx * barSec;
      chord.forEach((f, v) => {
        const osc = offline.createOscillator();
        osc.type = v % 2 === 0 ? 'sawtooth' : 'triangle';
        osc.frequency.setValueAtTime(f, t);
        osc.detune.value = (v - 1.5) * 8;
        const lp = offline.createBiquadFilter();
        lp.type = 'lowpass';
        lp.frequency.setValueAtTime(1400, t);
        const gain = offline.createGain();
        gain.gain.setValueAtTime(0.001, t);
        gain.gain.linearRampToValueAtTime(0.16, t + 0.08);
        gain.gain.setValueAtTime(0.15, t + barSec - 0.12);
        gain.gain.exponentialRampToValueAtTime(0.001, t + barSec);
        osc.connect(lp).connect(gain).connect(offline.destination);
        osc.start(t);
        osc.stop(t + barSec);
      });
    });
  }

  return offline.startRendering();
}
