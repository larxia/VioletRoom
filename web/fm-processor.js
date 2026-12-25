// VioletRoom FM Synthesis AudioWorklet Processor
// DX7-compatible 6-operator FM engine with 32 algorithms

class FMProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.sampleRate = sampleRate;
    this.voices = [];
    this.maxVoices = 16;
    this.patches = [];
    this.currentPatch = 0;
    this.masterVolume = 0.7;

    // Sine wavetable (2048 samples)
    this.sineTable = new Float32Array(2048);
    for (let i = 0; i < 2048; i++) {
      this.sineTable[i] = Math.sin(2 * Math.PI * i / 2048);
    }

    // Note frequency table
    this.noteFreqs = new Float64Array(128);
    for (let i = 0; i < 128; i++) {
      this.noteFreqs[i] = 440 * Math.pow(2, (i - 69) / 12);
    }

    // DX7 algorithm definitions - which operators are carriers (output to audio)
    // and which modulate which. Each algorithm is [carrier_indices, modulation_pairs]
    this.algorithms = this.buildAlgorithms();

    this.port.onmessage = (e) => this.handleMessage(e.data);
  }

  buildAlgorithms() {
    // DX7 32 algorithms - simplified modulation routing
    // Format: { carriers: [op indices that output], mods: [[src, dst], ...] }
    // Operators numbered 0-5 (op1=0 through op6=5)
    return [
      // Alg 1: 2→1, 4→3, 6→5→(4), carriers: 1,3
      { carriers: [0,2], mods: [[1,0],[3,2],[5,4],[4,2]] },
      // Alg 2: 2→1, 4→3, 6→5, carriers: 1,3,5
      { carriers: [0,2,4], mods: [[1,0],[3,2],[5,4]] },
      // Alg 3: 3→2→1, 6→5→4, carriers: 1,4
      { carriers: [0,3], mods: [[2,0],[1,2],[5,3],[4,5]] },
      // Alg 4: 4→3→2→1, 6→5, carriers: 1,5
      { carriers: [0,4], mods: [[3,0],[2,3],[1,2],[5,4]] },
      // Alg 5: 2→1, 4→3, 6→5, carriers: 1,3,5
      { carriers: [0,2,4], mods: [[1,0],[3,2],[5,4]] },
      // Alg 6: 5→4→3→2→1, 6 carrier, carriers: 1,6
      { carriers: [0,5], mods: [[4,0],[3,4],[2,3],[1,2]] },
      // Alg 7: 2→1, 3+4→(sum), 6→5, carriers: 1,3,5
      { carriers: [0,2,4], mods: [[1,0],[3,2],[5,4]] },
      // Alg 8: 4→3→2→1, 6→5, carriers: 1,5
      { carriers: [0,4], mods: [[1,0],[2,1],[3,2],[5,4]] },
      // Alg 9: 2→1, 3→(1), 6→5→4, carriers: 1,4
      { carriers: [0,3], mods: [[1,0],[2,0],[5,3],[4,5]] },
      // Alg 10: 3→2→1, 6→5→4, carriers: 1,4
      { carriers: [0,3], mods: [[2,0],[1,2],[5,3],[4,5]] },
      // Alg 11: 2→1, 5→4→3, 6, carriers: 1,3,6
      { carriers: [0,2,5], mods: [[1,0],[4,2],[3,4]] },
      // Alg 12: 2→1, 4→3, 5, 6, carriers: 1,3,5,6
      { carriers: [0,2,4,5], mods: [[1,0],[3,2]] },
      // Alg 13: 2→1, 4→3, 5, 6, carriers: 1,3,5,6
      { carriers: [0,2,4,5], mods: [[1,0],[3,2]] },
      // Alg 14: 2→1, 3, 4→(1), 6→5, carriers: 1,3,5
      { carriers: [0,2,4], mods: [[1,0],[3,0],[5,4]] },
      // Alg 15: 2→1, 3→(1), 5→4, 6, carriers: 1,4,6
      { carriers: [0,3,5], mods: [[1,0],[2,0],[4,3]] },
      // Alg 16: 2→1, 3+5→(1), 6→4, carriers: 1,4
      { carriers: [0,3], mods: [[1,0],[2,0],[4,0],[5,3]] },
      // Alg 17: 2→1, 3→(1), 4, 6→5, carriers: 1,4,5
      { carriers: [0,3,4], mods: [[1,0],[2,0],[5,4]] },
      // Alg 18: 3→2→1, 4, 5, 6, carriers: 1,4,5,6
      { carriers: [0,3,4,5], mods: [[2,0],[1,2]] },
      // Alg 19: 2→1, 3, 6→4+5, carriers: 1,3,4,5
      { carriers: [0,2,3,4], mods: [[1,0],[5,3],[5,4]] },
      // Alg 20: 3→1+2, 6→4+5, carriers: 1,2,4,5
      { carriers: [0,1,3,4], mods: [[2,0],[2,1],[5,3],[5,4]] },
      // Alg 21: 3→1+2, 6→4, 5, carriers: 1,2,4,5
      { carriers: [0,1,3,4], mods: [[2,0],[2,1],[5,3]] },
      // Alg 22: 2→1, 3, 6→4+5, carriers: 1,3,4,5
      { carriers: [0,2,3,4], mods: [[1,0],[5,3],[5,4]] },
      // Alg 23: 2→1, 3, 4, 6→5, carriers: 1,3,4,5
      { carriers: [0,2,3,4], mods: [[1,0],[5,4]] },
      // Alg 24: 2→1, 3, 4, 5, 6, carriers: 1,3,4,5,6
      { carriers: [0,2,3,4,5], mods: [[1,0]] },
      // Alg 25: 2→1, 3, 4, 5, 6, carriers: 1,3,4,5,6
      { carriers: [0,2,3,4,5], mods: [[1,0]] },
      // Alg 26: 2→1, 3, 6→5, 4, carriers: 1,3,4,5
      { carriers: [0,2,3,4], mods: [[1,0],[5,4]] },
      // Alg 27: 3→2, 1, 6→5, 4, carriers: 1,2,4,5
      { carriers: [0,1,3,4], mods: [[2,1],[5,4]] },
      // Alg 28: 5→4→3, 2→1, 6, carriers: 1,3,6
      { carriers: [0,2,5], mods: [[1,0],[4,2],[3,4]] },
      // Alg 29: 2→1, 3, 4, 5, 6, carriers: 1,3,4,5,6
      { carriers: [0,2,3,4,5], mods: [[1,0]] },
      // Alg 30: 3→2→1, 4, 5, 6, carriers: 1,4,5,6
      { carriers: [0,3,4,5], mods: [[2,0],[1,2]] },
      // Alg 31: 1,2,3,4,5,6 all carriers
      { carriers: [0,1,2,3,4,5], mods: [] },
      // Alg 32: all carriers, 6 has feedback
      { carriers: [0,1,2,3,4,5], mods: [] },
    ];
  }

  handleMessage(msg) {
    switch(msg.type) {
      case 'loadPatches':
        this.loadPatches(msg.data);
        break;
      case 'noteOn':
        this.noteOn(msg.note, msg.velocity);
        break;
      case 'noteOff':
        this.noteOff(msg.note);
        break;
      case 'selectPatch':
        this.currentPatch = msg.patch;
        break;
      case 'setVolume':
        this.masterVolume = msg.value;
        break;
      case 'allNotesOff':
        this.voices = [];
        break;
    }
  }

  loadPatches(syxBytes) {
    // Parse DX7 VMEM bulk dump
    // Header: F0 43 00 09 20 00, then 4096 bytes of 32x128-byte voices, checksum, F7
    const dataStart = 6;
    this.patches = [];

    for (let v = 0; v < 32; v++) {
      const offset = dataStart + v * 128;
      const voice = this.unpackVoice(syxBytes, offset);
      this.patches.push(voice);
    }

    this.port.postMessage({ type: 'patchesLoaded', count: this.patches.length });
  }

  unpackVoice(data, offset) {
    // Unpack VMEM (128-byte packed) format to VCED (155-byte) format
    const ops = [];

    for (let op = 0; op < 6; op++) {
      const o = offset + op * 17;
      const eg_rates = [data[o], data[o+1], data[o+2], data[o+3]];
      const eg_levels = [data[o+4], data[o+5], data[o+6], data[o+7]];
      const bp = data[o+8];
      const ld = data[o+9];
      const rd = data[o+10];
      const lc_rc = data[o+11];
      const lc = lc_rc & 0x03;
      const rc = (lc_rc >> 2) & 0x03;
      const dt_rs = data[o+12];
      const rs = dt_rs & 0x07;
      const detune = (dt_rs >> 3) & 0x0F;
      const kvs_ams = data[o+13];
      const ams = kvs_ams & 0x03;
      const kvs = (kvs_ams >> 2) & 0x07;
      const ol = data[o+14];
      const fc_m = data[o+15];
      const mode = fc_m & 0x01;
      const fc = (fc_m >> 1) & 0x1F;
      const ff = data[o+16];

      ops.push({
        eg_rates, eg_levels,
        breakpoint: bp, leftDepth: ld, rightDepth: rd,
        leftCurve: lc, rightCurve: rc,
        rateScaling: rs, detune: detune - 7,
        ams, kvs, outputLevel: ol,
        freqMode: mode, freqCoarse: fc, freqFine: ff
      });
    }

    const o = offset + 102;
    const peg_rates = [data[o], data[o+1], data[o+2], data[o+3]];
    const peg_levels = [data[o+4], data[o+5], data[o+6], data[o+7]];
    const algo = data[o+8] & 0x1F;
    const fb_oks = data[o+9];
    const feedback = fb_oks & 0x07;
    const oks = (fb_oks >> 3) & 0x01;
    const lfo_speed = data[o+10];
    const lfo_delay = data[o+11];
    const lfo_pmd = data[o+12];
    const lfo_amd = data[o+13];
    const lfo_ks_ws_pms = data[o+14];
    const lfo_sync = lfo_ks_ws_pms & 0x01;
    const lfo_wave = (lfo_ks_ws_pms >> 1) & 0x07;
    const lfo_pms = (lfo_ks_ws_pms >> 4) & 0x07;
    const transpose = data[o+15];

    // Name at bytes 118-127
    let name = '';
    for (let i = 0; i < 10; i++) {
      const c = data[offset + 118 + i];
      name += (c >= 32 && c < 127) ? String.fromCharCode(c) : ' ';
    }

    return {
      ops, algorithm: algo, feedback, oscKeySync: oks,
      lfoSpeed: lfo_speed, lfoDelay: lfo_delay,
      lfoPMD: lfo_pmd, lfoAMD: lfo_amd,
      lfoSync: lfo_sync, lfoWave: lfo_wave, lfoPMS: lfo_pms,
      pegRates: peg_rates, pegLevels: peg_levels,
      transpose, name: name.trim()
    };
  }

  noteOn(note, velocity) {
    // Steal oldest voice if at max
    if (this.voices.length >= this.maxVoices) {
      this.voices.shift();
    }

    const patch = this.patches[this.currentPatch];
    if (!patch) return;

    const freq = this.noteFreqs[note];
    const vel = velocity / 127;

    const voice = {
      note, freq, velocity: vel,
      phase: new Float64Array(6),
      envPhase: new Float64Array(6), // 0-3 for R1-R4, 4=release, 5=off
      envLevel: new Float64Array(6),
      envTarget: new Float64Array(6),
      fbSample: [0, 0],
      released: false,
      age: 0,
      patch
    };

    // Initialize envelopes - start attack (phase 0)
    for (let op = 0; op < 6; op++) {
      voice.envPhase[op] = 0;
      voice.envLevel[op] = 0;
      voice.envTarget[op] = patch.ops[op].eg_levels[0] / 99;
    }

    this.voices.push(voice);
  }

  noteOff(note) {
    for (const voice of this.voices) {
      if (voice.note === note && !voice.released) {
        voice.released = true;
        for (let op = 0; op < 6; op++) {
          voice.envPhase[op] = 4; // release phase
        }
      }
    }
  }

  getOpFreq(patch, opIndex, baseFreq) {
    const op = patch.ops[opIndex];
    if (op.freqMode === 0) {
      // Ratio mode
      let ratio = op.freqCoarse === 0 ? 0.5 : op.freqCoarse;
      ratio += op.freqFine * 0.01 * ratio;
      return baseFreq * ratio;
    } else {
      // Fixed frequency mode
      const fixed = Math.pow(10, op.freqCoarse % 4) * (1 + op.freqFine / 100);
      return fixed;
    }
  }

  processEnvelope(voice, opIndex) {
    const op = voice.patch.ops[opIndex];
    const phase = voice.envPhase[opIndex];

    if (phase >= 5) return 0; // off

    let rate, targetLevel;

    if (phase === 4) {
      // Release
      rate = op.eg_rates[3];
      targetLevel = 0;
    } else {
      rate = op.eg_rates[phase];
      targetLevel = op.eg_levels[phase] / 99;
    }

    // DX7 envelope rate to time constant
    const speed = Math.pow(2, (rate - 50) / 8) * 0.001;
    const current = voice.envLevel[opIndex];

    if (Math.abs(current - targetLevel) < 0.001) {
      voice.envLevel[opIndex] = targetLevel;
      if (phase < 3) {
        voice.envPhase[opIndex] = phase + 1;
      } else if (phase === 4 && targetLevel === 0) {
        voice.envPhase[opIndex] = 5; // off
      }
    } else {
      voice.envLevel[opIndex] += (targetLevel - current) * speed;
    }

    return voice.envLevel[opIndex];
  }

  sin(phase) {
    const idx = ((phase % 1) * 2048) | 0;
    return this.sineTable[idx & 2047];
  }

  renderVoice(voice) {
    const patch = voice.patch;
    const algo = this.algorithms[patch.algorithm] || this.algorithms[0];
    const opOut = new Float64Array(6);
    const opFreqs = new Float64Array(6);

    // Compute operator frequencies
    for (let i = 0; i < 6; i++) {
      opFreqs[i] = this.getOpFreq(patch, i, voice.freq);
    }

    // Process envelopes
    const envLevels = new Float64Array(6);
    let allOff = true;
    for (let i = 0; i < 6; i++) {
      envLevels[i] = this.processEnvelope(voice, i);
      if (voice.envPhase[i] < 5) allOff = false;
    }

    if (allOff) {
      voice.dead = true;
      return 0;
    }

    // Compute output level scaling (DX7 TL to amplitude)
    const opAmps = new Float64Array(6);
    for (let i = 0; i < 6; i++) {
      const tl = patch.ops[i].outputLevel;
      // DX7 output level: 0=silent, 99=max
      opAmps[i] = Math.pow(10, (tl - 99) * 0.05) * envLevels[i];
      // Velocity sensitivity
      const kvs = patch.ops[i].kvs;
      if (kvs > 0) {
        opAmps[i] *= (1 - kvs/7) + (kvs/7) * voice.velocity;
      }
    }

    // Render operators according to algorithm
    // First pass: modulators (compute all, store outputs)
    // Process from op6 down to op1 (modulators first)
    for (let i = 5; i >= 0; i--) {
      let modInput = 0;

      // Sum modulation inputs from other operators
      for (const [src, dst] of algo.mods) {
        if (dst === i) {
          modInput += opOut[src];
        }
      }

      // Feedback (op6, index 5)
      if (i === 5 && patch.feedback > 0) {
        const fbAmt = patch.feedback / 7;
        modInput += (voice.fbSample[0] + voice.fbSample[1]) * 0.5 * fbAmt * Math.PI;
      }

      // Advance phase
      voice.phase[i] += opFreqs[i] / this.sampleRate;

      // Compute operator output
      opOut[i] = this.sin(voice.phase[i] + modInput) * opAmps[i];
    }

    // Update feedback
    voice.fbSample[1] = voice.fbSample[0];
    voice.fbSample[0] = opOut[5];

    // Sum carrier outputs
    let output = 0;
    for (const c of algo.carriers) {
      output += opOut[c];
    }

    // Normalize by number of carriers
    output /= Math.max(algo.carriers.length, 1);

    voice.age++;
    return output;
  }

  process(inputs, outputs, parameters) {
    const output = outputs[0];
    const left = output[0];
    const right = output[1];

    if (!left) return true;

    for (let i = 0; i < left.length; i++) {
      let sample = 0;

      for (const voice of this.voices) {
        sample += this.renderVoice(voice);
      }

      sample *= this.masterVolume;

      // Soft clip
      if (sample > 1) sample = 1 - 1 / (sample + 1);
      else if (sample < -1) sample = -1 + 1 / (-sample + 1);

      left[i] = sample;
      if (right) right[i] = sample;
    }

    // Remove dead voices
    this.voices = this.voices.filter(v => !v.dead);

    return true;
  }
}

registerProcessor('fm-processor', FMProcessor);
