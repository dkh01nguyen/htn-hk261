import type { TelemetryLabelName, TelemetryPoint } from "../api/types";

export enum TelemetryLabel {
  OPTIMAL = 0,
  STOMATAL_CLOSURE = 1,
  FUNGAL_RISK = 2,
  CO2_STARVATION = 3,
  CO2_EXCESS = 4,
}

export type TinyMlTone = "ok" | "warn" | "danger" | "info" | "neutral";

export interface TinyMlStatus {
  label: number | null;
  labelName: TelemetryLabelName | null;
  anomaly: boolean | null;
  tone: TinyMlTone;
}

const VALID_LABEL_NAMES: Record<number, TelemetryLabelName> = {
  [TelemetryLabel.OPTIMAL]: "OPTIMAL",
  [TelemetryLabel.STOMATAL_CLOSURE]: "STOMATAL_CLOSURE",
  [TelemetryLabel.FUNGAL_RISK]: "FUNGAL_RISK",
  [TelemetryLabel.CO2_STARVATION]: "CO2_STARVATION",
  [TelemetryLabel.CO2_EXCESS]: "CO2_EXCESS",
};

export function normalizeTinyMlLabel(rawLabel: unknown): number | null {
  if (rawLabel === null || rawLabel === undefined || typeof rawLabel === "boolean") {
    return null;
  }
  const num = Number(rawLabel);
  if (!Number.isFinite(num)) return null;
  const rounded = Math.round(num);
  return rounded in VALID_LABEL_NAMES ? rounded : null;
}

export function getTinyMlLabelName(label: number | null): TelemetryLabelName | null {
  if (label === null) return null;
  return VALID_LABEL_NAMES[label] ?? null;
}

export function getTinyMlTone(label: number | null, anomaly: boolean | null): TinyMlTone {
  if (label === TelemetryLabel.OPTIMAL) return anomaly ? "warn" : "ok";
  if (label === TelemetryLabel.STOMATAL_CLOSURE || label === TelemetryLabel.CO2_EXCESS) {
    return "danger";
  }
  if (label === TelemetryLabel.FUNGAL_RISK) return "info";
  if (label === TelemetryLabel.CO2_STARVATION) return "warn";
  if (anomaly === true) return "danger";
  if (anomaly === false) return "ok";
  return "neutral";
}

export function getTinyMlStatus(
  point: Pick<TelemetryPoint, "label" | "label_name" | "anomaly"> | null | undefined,
): TinyMlStatus {
  if (!point) {
    return { label: null, labelName: null, anomaly: null, tone: "neutral" };
  }
  const label = normalizeTinyMlLabel(point.label);
  const labelName = point.label_name ?? getTinyMlLabelName(label);
  const anomaly =
    point.anomaly !== null && point.anomaly !== undefined
      ? Boolean(point.anomaly)
      : label !== null
        ? label !== TelemetryLabel.OPTIMAL
        : null;
  return {
    label,
    labelName,
    anomaly,
    tone: getTinyMlTone(label, anomaly),
  };
}
