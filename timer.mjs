export const intervals = [20, 300, 600, 1200, 1800, 2700, 3600]
export function settings(raw = {}) {
  return {
    seconds: intervals.includes(raw?.seconds) ? raw.seconds : 1200,
    top: raw?.top !== false,
    pass: raw?.pass === true,
    opacity: [1, .8, .6, .4].includes(raw?.opacity) ? raw.opacity : 1
  }
}

export function frame(elapsed, {seconds, pass}) {
  const progress = Math.max(0, Math.min(1, elapsed / seconds))
  return {
    progress,
    alert: progress === 1,
    reset: pass && elapsed >= seconds + 7
  }
}

const palette = [[54,185,132], [146,204,83], [253,202,64], [255,147,62], [246,87,80]]
export function shell(progress) {
  const index = Math.min(3, Math.floor(progress * 4))
  return palette[index].map((start, i) =>
    Math.round(start + (palette[index + 1][i] - start) * (progress * 4 - index)))
}
