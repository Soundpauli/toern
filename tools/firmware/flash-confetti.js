export function celebrateFlash(progress) {
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) return;

  const { left, width, top } = progress.getBoundingClientRect();
  const originX = left + width / 2;
  const originY = Math.max(innerHeight * .25, Math.min(top, innerHeight * .72));
  const spread = Math.min(innerWidth * .42, 460);
  const colors = ['#ff3b30', '#1e7fd9', '#eca531', '#278768'];
  const overlay = document.createElement('div');
  overlay.className = 'flash-confetti';
  overlay.setAttribute('aria-hidden', 'true');
  document.body.append(overlay);

  const animations = [];
  for (let i = 0; i < 44; i++) {
    const piece = document.createElement('span');
    const x = (Math.random() * 2 - 1) * spread;
    const lift = 65 + Math.random() * 155;
    piece.style.left = `${originX}px`;
    piece.style.top = `${originY}px`;
    piece.style.background = colors[i % colors.length];
    overlay.append(piece);
    animations.push(piece.animate([
      { transform: 'translate(0, 0) rotate(0deg)', easing: 'cubic-bezier(.15,.55,.35,1)' },
      { transform: `translate(${x * .6}px, ${-lift}px) rotate(160deg)`, offset: .37, easing: 'ease-in' },
      { transform: `translate(${x}px, ${120 + Math.random() * 160}px) rotate(480deg)`, opacity: 0 },
    ], { duration: 1050 + Math.random() * 650, fill: 'both' }).finished);
  }
  void Promise.allSettled(animations).then(() => overlay.remove());
}
