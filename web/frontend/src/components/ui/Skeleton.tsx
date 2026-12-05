export function SkeletonLine({
  width = "100%",
  height = "1rem",
}: {
  width?: string | number;
  height?: string | number;
}) {
  return (
    <div
      className="skeleton"
      style={{ width, height }}
      aria-hidden="true"
    />
  );
}

export function SkeletonCard({ height = 140 }: { height?: number }) {
  return (
    <div className="glass-card" aria-busy="true" style={{ display: "grid", gap: "0.75rem" }}>
      <SkeletonLine width="42%" height="1.1rem" />
      <SkeletonLine width="100%" height={Math.max(48, height - 60)} />
    </div>
  );
}
