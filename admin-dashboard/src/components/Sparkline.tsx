"use client";

interface SparklineProps {
  values: number[];
  color?: string;
  label: string;
  unit?: string;
}

export function Sparkline({ values, color = "#38bdf8", label, unit = "" }: SparklineProps) {
  const width = 260;
  const height = 64;
  const latest = values.length ? values[values.length - 1] : 0;

  let path = "";
  if (values.length > 1) {
    const min = Math.min(...values);
    const max = Math.max(...values);
    const span = max - min || 1;
    path = values
      .map((v, i) => {
        const x = (i / (values.length - 1)) * width;
        const y = height - 6 - ((v - min) / span) * (height - 12);
        return `${i === 0 ? "M" : "L"}${x.toFixed(1)},${y.toFixed(1)}`;
      })
      .join(" ");
  }

  return (
    <div className="rounded-lg border border-slate-800 bg-slate-900/70 p-3">
      <div className="mb-2 flex items-baseline justify-between">
        <span className="text-xs font-medium uppercase tracking-wider text-slate-400">{label}</span>
        <span className="font-mono text-sm font-semibold text-slate-100">
          {latest.toFixed(1)} {unit}
        </span>
      </div>
      <svg viewBox={`0 0 ${width} ${height}`} className="h-16 w-full overflow-visible">
        <line x1="0" y1={height - 1} x2={width} y2={height - 1} stroke="#1e293b" strokeWidth="1" />
        {path ? (
          <path d={path} fill="none" stroke={color} strokeWidth="2" strokeLinecap="round" />
        ) : (
          <text x="8" y="36" fill="#64748b" fontSize="11">
            Waiting for telemetry...
          </text>
        )}
      </svg>
    </div>
  );
}
