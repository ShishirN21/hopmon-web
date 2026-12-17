// Zero-dependency Web Audio Standard MIDI File (SMF) synthesizer for Hopmon
// Plays Music01.mid - Music04.mid (Copyright T. Kinoshita) in browsers.
(function () {
  'use strict';

  class HopmonMidiPlayer {
    constructor() {
      this.ctx = null;
      this.masterGain = null;
      this.muted = false;
      this.volume = 0.42;
      this.events = [];
      this.durationSec = 0;
      this.playing = false;
      this.paused = false;
      this.startTime = 0;
      this.pauseOffset = 0;
      this.nextEventIdx = 0;
      this.timerId = null;
      this.activeVoices = new Set();
      this.channelState = Array.from({ length: 16 }, () => ({
        program: 0,
        volume: 100,
        expression: 127,
        pan: 64,
        pitchBend: 0
      }));
      this.noiseBuffer = null;

      const unlock = () => {
        this._ensureContext();
        if (this.ctx && this.ctx.state === 'suspended') {
          this.ctx.resume().catch(() => {});
        }
      };
      window.addEventListener('pointerdown', unlock, { passive: true });
      window.addEventListener('keydown', unlock, { passive: true });
    }

    _ensureContext() {
      if (!this.ctx) {
        const AC = window.AudioContext || window.webkitAudioContext;
        if (!AC) return null;
        this.ctx = new AC();
        this.masterGain = this.ctx.createGain();
        this.masterGain.gain.value = this.muted ? 0 : this.volume;
        this.masterGain.connect(this.ctx.destination);

        // Pre-build white noise buffer for percussion
        const sr = this.ctx.sampleRate;
        this.noiseBuffer = this.ctx.createBuffer(1, sr, sr);
        const data = this.noiseBuffer.getChannelData(0);
        for (let i = 0; i < sr; i++) {
          data[i] = Math.random() * 2 - 1;
        }
      }
      return this.ctx;
    }

    setMuted(muted) {
      this.muted = !!muted;
      if (this.masterGain && this.ctx) {
        this.masterGain.gain.setTargetAtTime(
          this.muted ? 0 : this.volume,
          this.ctx.currentTime,
          0.02
        );
      }
    }

    setVolume(vol) {
      this.volume = Math.max(0, Math.min(1, Number(vol) || 0));
      if (this.masterGain && this.ctx && !this.muted) {
        this.masterGain.gain.setTargetAtTime(this.volume, this.ctx.currentTime, 0.02);
      }
    }

    playBytes(uint8Array, startPaused) {
      this.stop();
      if (!uint8Array || uint8Array.length < 14) return;
      try {
        const parsed = this._parseMidi(new Uint8Array(uint8Array));
        this.events = parsed.events;
        this.durationSec = parsed.durationSec;
      } catch (e) {
        console.warn('HopmonMidi parse error:', e);
        return;
      }
      this.pauseOffset = 0;
      this.nextEventIdx = 0;
      this.paused = !!startPaused;
      if (!this.paused) {
        this._startPlayback(0);
      }
    }

    replay(startPaused) {
      this._stopAllVoices();
      this._stopScheduler();
      this.pauseOffset = 0;
      this.nextEventIdx = 0;
      this.paused = !!startPaused;
      if (!this.paused && this.events.length > 0) {
        this._startPlayback(0);
      } else {
        this.playing = false;
      }
    }

    pause() {
      if (this.paused) return;
      this.paused = true;
      if (this.playing && this.ctx) {
        this.pauseOffset = Math.max(0, this.ctx.currentTime - this.startTime);
      }
      this.playing = false;
      this._stopScheduler();
      this._stopAllVoices();
    }

    resume() {
      if (!this.paused) return;
      this.paused = false;
      if (this.events.length > 0) {
        this._startPlayback(this.pauseOffset);
      }
    }

    stop() {
      this.playing = false;
      this.paused = false;
      this.pauseOffset = 0;
      this.nextEventIdx = 0;
      this._stopScheduler();
      this._stopAllVoices();
    }

    _startPlayback(offsetSec) {
      const ctx = this._ensureContext();
      if (!ctx || this.events.length === 0) return;
      if (ctx.state === 'suspended') {
        ctx.resume().catch(() => {});
      }
      this._resetChannels();
      this.playing = true;
      const clamped = this.durationSec > 0 ? (offsetSec % this.durationSec) : 0;
      this.startTime = ctx.currentTime - clamped;

      // Fast-forward channel/program state up to clamped offset
      let idx = 0;
      while (idx < this.events.length && this.events[idx].time < clamped) {
        const ev = this.events[idx];
        if (ev.type === 'program') {
          this.channelState[ev.ch].program = ev.program;
        } else if (ev.type === 'cc') {
          this._applyCC(ev.ch, ev.cc, ev.val);
        } else if (ev.type === 'bend') {
          this.channelState[ev.ch].pitchBend = ev.bend;
        }
        idx++;
      }
      this.nextEventIdx = idx;
      this._stopScheduler();
      this.timerId = setInterval(() => this._schedule(), 40);
      this._schedule();
    }

    _stopScheduler() {
      if (this.timerId !== null) {
        clearInterval(this.timerId);
        this.timerId = null;
      }
    }

    _resetChannels() {
      for (let i = 0; i < 16; i++) {
        this.channelState[i].program = 0;
        this.channelState[i].volume = 100;
        this.channelState[i].expression = 127;
        this.channelState[i].pan = 64;
        this.channelState[i].pitchBend = 0;
      }
    }

    _applyCC(ch, cc, val) {
      const st = this.channelState[ch];
      if (cc === 7) st.volume = val;
      else if (cc === 11) st.expression = val;
      else if (cc === 10) st.pan = val;
      else if (cc === 121) {
        st.volume = 100;
        st.expression = 127;
        st.pitchBend = 0;
      }
    }

    _schedule() {
      if (!this.playing || this.paused || !this.ctx) return;
      if (this.ctx.state === 'suspended') return;

      const lookahead = 0.25;
      const now = this.ctx.currentTime;
      const songNow = now - this.startTime;

      while (this.nextEventIdx < this.events.length) {
        const ev = this.events[this.nextEventIdx];
        if (ev.time > songNow + lookahead) break;
        const when = this.startTime + ev.time;
        this._dispatchEvent(ev, Math.max(now, when));
        this.nextEventIdx++;
      }

      // Loop seamlessly at end of sequence
      if (this.nextEventIdx >= this.events.length && songNow >= this.durationSec) {
        this.startTime += Math.max(this.durationSec, 0.25);
        this.nextEventIdx = 0;
        this._resetChannels();
      }
    }

    _dispatchEvent(ev, when) {
      if (ev.type === 'program') {
        this.channelState[ev.ch].program = ev.program;
      } else if (ev.type === 'cc') {
        this._applyCC(ev.ch, ev.cc, ev.val);
      } else if (ev.type === 'bend') {
        this.channelState[ev.ch].pitchBend = ev.bend;
      } else if (ev.type === 'note') {
        if (ev.ch === 9) {
          this._playDrum(ev.note, ev.vel, when);
        } else {
          this._playNote(ev.ch, ev.note, ev.vel, ev.dur, when);
        }
      }
    }

    _midiFreq(note, bendSemis) {
      return 440 * Math.pow(2, (note + bendSemis - 69) / 12);
    }

    _programTimbre(program) {
      // Map GM program groups to oscillator waveform + envelope shape
      if (program <= 7)   return { wave: 'triangle', atk: 0.008, dec: 0.35, sus: 0.25, rel: 0.14, gain: 0.85 }; // Piano
      if (program <= 15)  return { wave: 'sine',     atk: 0.005, dec: 0.28, sus: 0.10, rel: 0.12, gain: 0.75 }; // Chromatic Perc (Vibraphone/Marimba)
      if (program <= 23)  return { wave: 'sawtooth', atk: 0.015, dec: 0.12, sus: 0.70, rel: 0.10, gain: 0.45 }; // Organ
      if (program <= 31)  return { wave: 'sawtooth', atk: 0.006, dec: 0.20, sus: 0.35, rel: 0.10, gain: 0.42 }; // Guitar
      if (program <= 39)  return { wave: 'triangle', atk: 0.006, dec: 0.15, sus: 0.55, rel: 0.08, gain: 0.95 }; // Bass
      if (program <= 55)  return { wave: 'sawtooth', atk: 0.055, dec: 0.20, sus: 0.65, rel: 0.22, gain: 0.36 }; // Strings / Choir
      if (program <= 79)  return { wave: 'sawtooth', atk: 0.025, dec: 0.15, sus: 0.65, rel: 0.12, gain: 0.42 }; // Brass / Reed / Pipe
      if (program <= 95)  return { wave: 'square',   atk: 0.010, dec: 0.15, sus: 0.55, rel: 0.12, gain: 0.32 }; // Synth Lead / Pad
      return                     { wave: 'triangle', atk: 0.012, dec: 0.25, sus: 0.45, rel: 0.15, gain: 0.50 }; // Synth FX / Ethnic
    }

    _playNote(ch, note, vel, dur, when) {
      if (this.activeVoices.size > 48) return;
      const ctx = this.ctx;
      const st = this.channelState[ch];
      const timbre = this._programTimbre(st.program);
      const chGain = (st.volume / 127) * (st.expression / 127);
      const amp = Math.min(0.28, (vel / 127) * chGain * timbre.gain * 0.22);
      if (amp <= 0.001) return;

      const osc = ctx.createOscillator();
      const filter = ctx.createBiquadFilter();
      const env = ctx.createGain();

      osc.type = timbre.wave;
      const bendSemis = st.pitchBend * 2;
      osc.frequency.setValueAtTime(this._midiFreq(note, bendSemis), when);

      filter.type = 'lowpass';
      filter.frequency.setValueAtTime(timbre.wave === 'sawtooth' || timbre.wave === 'square' ? 2600 : 6000, when);

      const noteDur = Math.max(0.04, Math.min(dur, 4.0));
      const atkEnd = when + Math.min(timbre.atk, noteDur * 0.4);
      const decEnd = Math.min(when + noteDur, atkEnd + timbre.dec);
      const relEnd = when + noteDur + timbre.rel;

      env.gain.setValueAtTime(0.0001, when);
      env.gain.linearRampToValueAtTime(amp, atkEnd);
      env.gain.exponentialRampToValueAtTime(Math.max(0.0001, amp * timbre.sus), decEnd);
      env.gain.setValueAtTime(Math.max(0.0001, amp * timbre.sus), when + noteDur);
      env.gain.exponentialRampToValueAtTime(0.0001, relEnd);

      osc.connect(filter);
      filter.connect(env);
      env.connect(this.masterGain);

      const voice = { stop: () => { try { osc.stop(); osc.disconnect(); } catch (_) {} } };
      this.activeVoices.add(voice);
      osc.onended = () => {
        this.activeVoices.delete(voice);
        try { env.disconnect(); filter.disconnect(); } catch (_) {}
      };
      osc.start(when);
      osc.stop(relEnd + 0.02);
    }

    _playDrum(note, vel, when) {
      if (!this.noiseBuffer || this.activeVoices.size > 48) return;
      const ctx = this.ctx;
      const st = this.channelState[9];
      const amp = Math.min(0.32, (vel / 127) * (st.volume / 127) * 0.25);
      if (amp <= 0.002) return;

      if (note === 35 || note === 36) {
        // Kick drum
        const osc = ctx.createOscillator();
        const env = ctx.createGain();
        osc.type = 'sine';
        osc.frequency.setValueAtTime(140, when);
        osc.frequency.exponentialRampToValueAtTime(42, when + 0.11);
        env.gain.setValueAtTime(amp * 1.3, when);
        env.gain.exponentialRampToValueAtTime(0.0001, when + 0.16);
        osc.connect(env);
        env.connect(this.masterGain);
        const voice = { stop: () => { try { osc.stop(); } catch (_) {} } };
        this.activeVoices.add(voice);
        osc.onended = () => this.activeVoices.delete(voice);
        osc.start(when);
        osc.stop(when + 0.18);
      } else if (note === 38 || note === 40 || note === 37 || note === 39) {
        // Snare / Clap
        const src = ctx.createBufferSource();
        src.buffer = this.noiseBuffer;
        const bp = ctx.createBiquadFilter();
        bp.type = 'bandpass';
        bp.frequency.setValueAtTime(1800, when);
        const env = ctx.createGain();
        env.gain.setValueAtTime(amp * 0.9, when);
        env.gain.exponentialRampToValueAtTime(0.0001, when + 0.14);
        src.connect(bp);
        bp.connect(env);
        env.connect(this.masterGain);
        const voice = { stop: () => { try { src.stop(); } catch (_) {} } };
        this.activeVoices.add(voice);
        src.onended = () => this.activeVoices.delete(voice);
        src.start(when);
        src.stop(when + 0.16);
      } else if (note === 42 || note === 44 || note === 46 || note === 49 || note === 51 || note === 57) {
        // Hi-hat / Cymbal
        const dur = (note === 46 || note === 49 || note === 57) ? 0.28 : 0.06;
        const src = ctx.createBufferSource();
        src.buffer = this.noiseBuffer;
        const hp = ctx.createBiquadFilter();
        hp.type = 'highpass';
        hp.frequency.setValueAtTime(6500, when);
        const env = ctx.createGain();
        env.gain.setValueAtTime(amp * 0.55, when);
        env.gain.exponentialRampToValueAtTime(0.0001, when + dur);
        src.connect(hp);
        hp.connect(env);
        env.connect(this.masterGain);
        const voice = { stop: () => { try { src.stop(); } catch (_) {} } };
        this.activeVoices.add(voice);
        src.onended = () => this.activeVoices.delete(voice);
        src.start(when);
        src.stop(when + dur + 0.02);
      } else {
        // Tom / Other perc
        const osc = ctx.createOscillator();
        const env = ctx.createGain();
        osc.type = 'triangle';
        const baseFreq = 90 + (note % 24) * 14;
        osc.frequency.setValueAtTime(baseFreq, when);
        osc.frequency.exponentialRampToValueAtTime(baseFreq * 0.55, when + 0.10);
        env.gain.setValueAtTime(amp * 0.7, when);
        env.gain.exponentialRampToValueAtTime(0.0001, when + 0.12);
        osc.connect(env);
        env.connect(this.masterGain);
        const voice = { stop: () => { try { osc.stop(); } catch (_) {} } };
        this.activeVoices.add(voice);
        osc.onended = () => this.activeVoices.delete(voice);
        osc.start(when);
        osc.stop(when + 0.14);
      }
    }

    _stopAllVoices() {
      for (const v of this.activeVoices) {
        v.stop();
      }
      this.activeVoices.clear();
    }

    _parseMidi(bytes) {
      let pos = 0;
      const u16 = () => { const v = (bytes[pos] << 8) | bytes[pos + 1]; pos += 2; return v; };
      const u32 = () => { const v = ((bytes[pos] << 24) | (bytes[pos + 1] << 16) | (bytes[pos + 2] << 8) | bytes[pos + 3]) >>> 0; pos += 4; return v; };
      const vlq = () => {
        let v = 0;
        while (pos < bytes.length) {
          const b = bytes[pos++];
          v = (v << 7) | (b & 0x7f);
          if ((b & 0x80) === 0) break;
        }
        return v;
      };

      // MThd
      pos += 4;
      const hdrLen = u32();
      pos += 2; // format
      const nTracks = u16();
      const division = u16();
      pos = 8 + hdrLen;

      const rawEvents = [];
      let maxTick = 0;

      for (let t = 0; t < nTracks; t++) {
        if (pos + 8 > bytes.length) break;
        pos += 4; // MTrk
        const trkLen = u32();
        const end = Math.min(bytes.length, pos + trkLen);
        let tick = 0;
        let running = 0;

        while (pos < end) {
          tick += vlq();
          if (pos >= end) break;
          let st = bytes[pos];
          if (st < 0x80) {
            st = running;
          } else {
            pos++;
            if (st < 0xf0) running = st;
          }

          if (st === 0xff) {
            const metaType = bytes[pos++];
            const len = vlq();
            if (metaType === 0x51 && len === 3 && pos + 2 < end) {
              const usPerBeat = (bytes[pos] << 16) | (bytes[pos + 1] << 8) | bytes[pos + 2];
              rawEvents.push({ tick, order: 0, type: 'tempo', usPerBeat });
            }
            pos += len;
          } else if (st === 0xf0 || st === 0xf7) {
            const len = vlq();
            pos += len;
          } else {
            const hi = st & 0xf0;
            const ch = st & 0x0f;
            if (hi === 0xc0) {
              const program = bytes[pos++];
              rawEvents.push({ tick, order: 1, type: 'program', ch, program });
            } else if (hi === 0xd0) {
              pos++;
            } else if (hi === 0x80 || hi === 0x90) {
              const note = bytes[pos++];
              const vel = bytes[pos++];
              const isOn = (hi === 0x90 && vel > 0);
              rawEvents.push({ tick, order: isOn ? 3 : 2, type: isOn ? 'noteOn' : 'noteOff', ch, note, vel });
            } else if (hi === 0xb0) {
              const cc = bytes[pos++];
              const val = bytes[pos++];
              rawEvents.push({ tick, order: 1, type: 'cc', ch, cc, val });
            } else if (hi === 0xe0) {
              const lsb = bytes[pos++];
              const msb = bytes[pos++];
              const bend = (((msb << 7) | lsb) - 8192) / 8192;
              rawEvents.push({ tick, order: 1, type: 'bend', ch, bend });
            } else if (hi === 0xa0) {
              pos += 2;
            }
          }
        }
        if (tick > maxTick) maxTick = tick;
        pos = end;
      }

      rawEvents.sort((a, b) => (a.tick - b.tick) || (a.order - b.order));

      // Convert ticks -> seconds using tempo map
      let curTick = 0;
      let curTime = 0;
      let usPerBeat = 500000;
      const tickToSec = (tk) => {
        const dt = tk - curTick;
        curTime += (dt * (usPerBeat / 1e6)) / division;
        curTick = tk;
        return curTime;
      };

      const activeNotes = new Map();
      const events = [];

      for (const ev of rawEvents) {
        const tSec = tickToSec(ev.tick);
        if (ev.type === 'tempo') {
          usPerBeat = ev.usPerBeat;
        } else if (ev.type === 'program' || ev.type === 'cc' || ev.type === 'bend') {
          events.push({ ...ev, time: tSec });
        } else if (ev.type === 'noteOn') {
          const key = (ev.ch << 8) | ev.note;
          const noteObj = { time: tSec, type: 'note', ch: ev.ch, note: ev.note, vel: ev.vel, dur: 0.35 };
          events.push(noteObj);
          if (!activeNotes.has(key)) activeNotes.set(key, []);
          activeNotes.get(key).push(noteObj);
        } else if (ev.type === 'noteOff') {
          const key = (ev.ch << 8) | ev.note;
          const list = activeNotes.get(key);
          if (list && list.length > 0) {
            const noteObj = list.shift();
            noteObj.dur = Math.max(0.04, tSec - noteObj.time);
          }
        }
      }

      const durationSec = tickToSec(maxTick);
      return { events, durationSec };
    }
  }

  window.HopmonMidi = new HopmonMidiPlayer();
})();
