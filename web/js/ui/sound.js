// sound.js - phát tiếng báo và rung. Trình duyệt chỉ cho phát tiếng sau khi người dùng đã chạm vào trang.
let audio = null;
export function unlockSound() {
  const AC = window.AudioContext || window.webkitAudioContext;
  if (!AC) return;
  if (!audio) audio = new AC();
  if (audio.state === 'suspended') audio.resume().catch(() => { });
}
export const soundReady = () => !!audio && audio.state === 'running';

export function beep(level) {
  if (!soundReady()) return;
  const bad = level === 'bad', n = bad ? 3 : 1;
  for (let i = 0; i < n; i++) {
    const t = audio.currentTime + i * 0.22, osc = audio.createOscillator(), gain = audio.createGain();
    osc.type = 'square'; osc.frequency.value = bad ? 1200 : 880;
    gain.gain.setValueAtTime(0.0001, t);
    gain.gain.exponentialRampToValueAtTime(0.25, t + 0.01);
    gain.gain.exponentialRampToValueAtTime(0.0001, t + 0.16);
    osc.connect(gain).connect(audio.destination);
    osc.start(t); osc.stop(t + 0.18);
  }
}
export function buzz(level) { navigator.vibrate?.(level === 'bad' ? [200, 80, 200, 80, 200] : 150); }
