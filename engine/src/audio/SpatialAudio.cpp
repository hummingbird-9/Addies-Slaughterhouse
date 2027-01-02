// HummingbirdSRC - Web Audio 3D spatial sound implementation
#include "SpatialAudio.hpp"
#include <emscripten.h>

EM_JS(void, hb_audio_init, (), {
    if (window.__hbAudio) return;
    const A = { ctx: null, master: null, nextId: 1, handles: {}, cache: {} };
    window.__hbAudio = A;
    try {
        const Ctx = window.AudioContext || window.webkitAudioContext;
        if (!Ctx) return;
        A.ctx = new Ctx();
        A.master = A.ctx.createGain();
        A.master.gain.value = 0.9;
        A.master.connect(A.ctx.destination);
        const resume = function () {
            if (A.ctx && A.ctx.state === 'suspended') A.ctx.resume().catch(function () {});
        };
        window.addEventListener('pointerdown', resume, { passive: true });
        window.addEventListener('click', resume, { passive: true });
        window.addEventListener('keydown', resume, { passive: true });
        A.makePanner = function (px, py, pz, refDist, maxDist) {
            const p = A.ctx.createPanner();
            p.panningModel = 'HRTF';
            p.distanceModel = 'inverse';
            p.refDistance = refDist > 0 ? refDist : 1.4;
            p.maxDistance = maxDist > 0 ? maxDist : 30;
            p.rolloffFactor = 1.2;
            if (p.positionX) { p.positionX.value = px; p.positionY.value = py; p.positionZ.value = pz; }
            else if (p.setPosition) p.setPosition(px, py, pz);
            return p;
        };
        A.connectOut = function (node, spatial, px, py, pz, refDist, maxDist) {
            let panner = null;
            if (spatial) {
                panner = A.makePanner(px, py, pz, refDist, maxDist);
                node.connect(panner);
                panner.connect(A.master);
            } else {
                node.connect(A.master);
            }
            return panner;
        };
    } catch (err) {
        console.warn('[hb audio] init failed', err);
    }
});

EM_JS(void, hb_audio_resume, (), {
    const A = window.__hbAudio;
    if (A && A.ctx && A.ctx.state === 'suspended') A.ctx.resume().catch(function () {});
});

EM_JS(void, hb_audio_set_listener, (float px, float py, float pz, float fx, float fy, float fz, float ux, float uy, float uz), {
    const A = window.__hbAudio;
    if (!A || !A.ctx) return;
    const L = A.ctx.listener;
    const t = A.ctx.currentTime;
    if (L.positionX) {
        L.positionX.setTargetAtTime(px, t, 0.02);
        L.positionY.setTargetAtTime(py, t, 0.02);
        L.positionZ.setTargetAtTime(pz, t, 0.02);
        L.forwardX.setTargetAtTime(fx, t, 0.02);
        L.forwardY.setTargetAtTime(fy, t, 0.02);
        L.forwardZ.setTargetAtTime(fz, t, 0.02);
        L.upX.setTargetAtTime(ux, t, 0.02);
        L.upY.setTargetAtTime(uy, t, 0.02);
        L.upZ.setTargetAtTime(uz, t, 0.02);
    } else if (L.setPosition) {
        L.setPosition(px, py, pz);
        L.setOrientation(fx, fy, fz, ux, uy, uz);
    }
});

EM_JS(int, hb_audio_play_synth, (int kind, float freq, float duration, int spatial, float px, float py, float pz, float volume, int loop, float refDist, float maxDist), {
    const A = window.__hbAudio;
    if (!A || !A.ctx || !A.connectOut) return 0;
    const ctx = A.ctx;
    const t0 = ctx.currentTime;
    const outGain = ctx.createGain();
    outGain.gain.value = 1.0;
    const panner = A.connectOut(outGain, spatial, px, py, pz, refDist, maxDist);
    const gain = ctx.createGain();
    gain.gain.value = Math.max(0.0, volume);
    gain.connect(outGain);
    const voices = [];
    const mkOsc = function (type, f) {
        const o = ctx.createOscillator();
        o.type = type;
        o.frequency.value = f;
        return o;
    };
    const dur = Math.max(duration, 0.03);

    if (kind === 0 || kind === 5) {
        const o = mkOsc(kind === 5 ? 'triangle' : 'square', freq > 0 ? freq : 440);
        const g = ctx.createGain();
        g.gain.setValueAtTime(0.0001, t0);
        g.gain.exponentialRampToValueAtTime(kind === 5 ? 0.5 : 0.35, t0 + 0.012);
        g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
        if (kind === 5) {
            o.frequency.setValueAtTime(o.frequency.value, t0);
            o.frequency.exponentialRampToValueAtTime(o.frequency.value * 0.78, t0 + dur);
        }
        o.connect(g);
        g.connect(gain);
        voices.push({ node: o, start: t0, stop: t0 + dur + 0.03, loop: false });
    } else if (kind === 1) {
        const len = Math.max(1, Math.floor(ctx.sampleRate * dur));
        const buf = ctx.createBuffer(1, len, ctx.sampleRate);
        const data = buf.getChannelData(0);
        let last = 0;
        for (let i = 0; i < len; ++i) {
            const w = Math.random() * 2 - 1;
            last = (last + 0.10 * w) / 1.10;
            data[i] = last * 3.0 * Math.pow(1 - i / len, 2.4);
        }
        const s = ctx.createBufferSource();
        s.buffer = buf;
        const f = ctx.createBiquadFilter();
        f.type = 'lowpass';
        f.frequency.value = freq > 0 ? freq : 850;
        s.connect(f);
        f.connect(gain);
        voices.push({ node: s, start: t0, stop: t0 + dur + 0.03, loop: false });
    } else if (kind === 2) {
        const base = freq > 0 ? freq : 46;
        const o1 = mkOsc('sawtooth', base);
        const o2 = mkOsc('sine', base * 2.01);
        const o3 = mkOsc('sine', base * 0.5);
        const lp = ctx.createBiquadFilter();
        lp.type = 'lowpass';
        lp.frequency.value = 170;
        lp.Q.value = 1.4;
        const mix = ctx.createGain();
        mix.gain.value = 0.5;
        o1.connect(lp);
        o2.connect(lp);
        lp.connect(mix);
        o3.connect(mix);
        mix.connect(gain);
        voices.push({ node: o1, start: t0, stop: 0, loop: true });
        voices.push({ node: o2, start: t0, stop: 0, loop: true });
        voices.push({ node: o3, start: t0, stop: 0, loop: true });
    } else if (kind === 3) {
        const o = mkOsc('sawtooth', freq > 0 ? freq : 160);
        const bp = ctx.createBiquadFilter();
        bp.type = 'bandpass';
        bp.Q.value = 7;
        bp.frequency.setValueAtTime(560, t0);
        bp.frequency.linearRampToValueAtTime(300, t0 + dur);
        o.frequency.setValueAtTime(o.frequency.value, t0);
        o.frequency.linearRampToValueAtTime(o.frequency.value * 0.66, t0 + dur);
        const g = ctx.createGain();
        g.gain.setValueAtTime(0.0001, t0);
        g.gain.linearRampToValueAtTime(0.45, t0 + dur * 0.3);
        g.gain.exponentialRampToValueAtTime(0.0001, t0 + dur);
        o.connect(bp);
        bp.connect(g);
        g.connect(gain);
        voices.push({ node: o, start: t0, stop: t0 + dur + 0.05, loop: false });
    } else if (kind === 4) {
        const len = Math.floor(ctx.sampleRate * 2.5);
        const buf = ctx.createBuffer(1, len, ctx.sampleRate);
        const data = buf.getChannelData(0);
        let last = 0;
        for (let i = 0; i < len; ++i) {
            const w = Math.random() * 2 - 1;
            last = (last + 0.02 * w) / 1.02;
            data[i] = last * 6.0;
        }
        const s = ctx.createBufferSource();
        s.buffer = buf;
        s.loop = true;
        const f = ctx.createBiquadFilter();
        f.type = 'lowpass';
        f.frequency.value = freq > 0 ? freq : 300;
        s.connect(f);
        f.connect(gain);
        voices.push({ node: s, start: t0, stop: 0, loop: true });
    }

    for (let i = 0; i < voices.length; ++i) {
        const v = voices[i];
        try {
            v.node.start(v.start);
            if (!v.loop && v.stop > 0) v.node.stop(v.stop);
            else if (v.loop && !loop) v.node.stop(v.start + dur + 0.05);
        } catch (err) {}
    }
    const id = A.nextId++;
    const handle = { outGain: outGain, gain: gain, panner: panner, voices: voices, stopped: false };
    A.handles[id] = handle;
    if (!loop) {
        window.setTimeout(function () {
            if (handle.stopped) return;
            try { outGain.disconnect(); } catch (e) {}
            try { if (panner) panner.disconnect(); } catch (e) {}
            delete A.handles[id];
        }, (dur + 0.8) * 1000);
    }
    return id;
});

EM_JS(void, hb_audio_set_position, (int handle, float px, float py, float pz), {
    const A = window.__hbAudio;
    if (!A || !A.ctx) return;
    const h = A.handles[handle];
    if (!h || !h.panner) return;
    const p = h.panner, t = A.ctx.currentTime;
    if (p.positionX) {
        p.positionX.setTargetAtTime(px, t, 0.03);
        p.positionY.setTargetAtTime(py, t, 0.03);
        p.positionZ.setTargetAtTime(pz, t, 0.03);
    } else if (p.setPosition) {
        p.setPosition(px, py, pz);
    }
});

EM_JS(void, hb_audio_stop, (int handle), {
    const A = window.__hbAudio;
    if (!A) return;
    const h = A.handles[handle];
    if (!h) return;
    h.stopped = true;
    for (let i = 0; i < h.voices.length; ++i) {
        try { h.voices[i].node.stop(); } catch (e) {}
        try { h.voices[i].node.disconnect(); } catch (e) {}
    }
    try { h.gain.disconnect(); } catch (e) {}
    try { h.outGain.disconnect(); } catch (e) {}
    try { if (h.panner) h.panner.disconnect(); } catch (e) {}
    delete A.handles[handle];
});

EM_JS(int, hb_audio_play_url, (const char* url, int spatial, float px, float py, float pz, float volume, int loop, float refDist, float maxDist), {
    const A = window.__hbAudio;
    if (!A || !A.ctx || !A.connectOut) return 0;
    const ctx = A.ctx;
    const id = A.nextId++;
    const outGain = ctx.createGain();
    outGain.gain.value = 1.0;
    const panner = A.connectOut(outGain, spatial, px, py, pz, refDist, maxDist);
    const gain = ctx.createGain();
    gain.gain.value = volume;
    gain.connect(outGain);
    const handle = { outGain: outGain, gain: gain, panner: panner, voices: [], stopped: false };
    A.handles[id] = handle;
    const key = UTF8ToString(url);
    const start = function (buffer) {
        if (handle.stopped) return;
        const s = ctx.createBufferSource();
        s.buffer = buffer;
        s.loop = !!loop;
        s.connect(gain);
        s.start();
        handle.voices.push({ node: s, start: 0, stop: 0, loop: true });
    };
    if (A.cache[key]) { start(A.cache[key]); return id; }
    fetch(key).then(function (r) { return r.arrayBuffer(); })
        .then(function (ab) { return ctx.decodeAudioData(ab); })
        .then(function (buf) { A.cache[key] = buf; start(buf); })
        .catch(function (err) { console.warn('[hb audio] failed to load ' + key, err); });
    return id;
});

namespace hb {

void SpatialAudio::Init() { hb_audio_init(); }
void SpatialAudio::Resume() { hb_audio_resume(); }

void SpatialAudio::UpdateListener(const Vec3& position, const Vec3& forward, const Vec3& up) {
    hb_audio_set_listener(position.x, position.y, position.z, forward.x, forward.y, forward.z, up.x, up.y, up.z);
}

int SpatialAudio::PlaySynth(int kind, float frequency, float duration, bool spatial, const Vec3& position, float volume,
                            bool loop, float refDistance, float maxDistance) {
    return hb_audio_play_synth(kind, frequency, duration, spatial ? 1 : 0, position.x, position.y, position.z, volume,
                               loop ? 1 : 0, refDistance, maxDistance);
}

int SpatialAudio::PlayToneAt(float freq, float duration, const Vec3& position, float volume, int kind) {
    return PlaySynth(kind, freq, duration, true, position, volume, false, 1.4f, 24.0f);
}

int SpatialAudio::Play2D(int kind, float frequency, float duration, float volume, bool loop) {
    return PlaySynth(kind, frequency, duration, false, Vec3(0.0f, 0.0f, 0.0f), volume, loop, 1.0f, 10.0f);
}

int SpatialAudio::PlaySoundAt(const char* url, const Vec3& position, float volume, bool loop, float refDistance,
                              float maxDistance) {
    if (!url) return 0;
    return hb_audio_play_url(url, 1, position.x, position.y, position.z, volume, loop ? 1 : 0, refDistance, maxDistance);
}

void SpatialAudio::SetPosition(int handle, const Vec3& position) {
    if (handle > 0) hb_audio_set_position(handle, position.x, position.y, position.z);
}

void SpatialAudio::Stop(int handle) {
    if (handle > 0) hb_audio_stop(handle);
}

} // namespace hb
