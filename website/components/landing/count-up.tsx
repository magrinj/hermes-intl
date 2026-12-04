'use client';
import { useLayoutEffect, useRef } from 'react';

// Counts up once on load, writing to the DOM: no render per frame. The server HTML has the
// final value, and the hero's entrance hides the reset to 0.
export function CountUp({ to, delay = 300, duration = 900 }: { to: number; delay?: number; duration?: number }) {
  const ref = useRef<HTMLSpanElement>(null);

  useLayoutEffect(() => {
    const el = ref.current;
    if (!el || matchMedia('(prefers-reduced-motion: reduce)').matches) return;
    let frame = 0;
    const start = performance.now() + delay;
    const tick = (now: number) => {
      const t = Math.min(Math.max((now - start) / duration, 0), 1);
      el.textContent = String(Math.round(to * (1 - (1 - t) ** 4)));
      if (t < 1) frame = requestAnimationFrame(tick);
    };
    el.textContent = '0';
    frame = requestAnimationFrame(tick);
    return () => {
      cancelAnimationFrame(frame);
      el.textContent = String(to);
    };
  }, [to, delay, duration]);

  return (
    <span ref={ref} className="inline-block text-right tabular-nums" style={{ minWidth: `${String(to).length}ch` }}>
      {to}
    </span>
  );
}
