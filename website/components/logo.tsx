// "Aa" in a viewfinder: the magrin.fr corner brackets around a type specimen.
export function LogoMark({ size = 34 }: { size?: number }) {
  const k = 'absolute size-[26%] border-green';
  return (
    <span className="relative inline-flex shrink-0 items-center justify-center font-mono font-medium" style={{ width: size, height: size, fontSize: size * 0.36 }} aria-hidden="true">
      <span className={`${k} left-0 top-0 border-l-2 border-t-2`} />
      <span className={`${k} right-0 top-0 border-r-2 border-t-2`} />
      <span className={`${k} bottom-0 left-0 border-b-2 border-l-2`} />
      <span className={`${k} bottom-0 right-0 border-b-2 border-r-2`} />
      Aa
    </span>
  );
}

export function Wordmark() {
  return (
    <span className="flex items-center gap-2.5">
      <LogoMark size={28} />
      <span className="text-[16px] font-medium">hermes-intl</span>
    </span>
  );
}
