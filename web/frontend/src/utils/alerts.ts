import type { AlertItem, StationSummary } from "../api/types";
import type { ThresholdPrefs } from "../context/PrefsContext";
import { getTinyMlLabelName, normalizeTinyMlLabel } from "./tinyml";

export function formatAlertTitle(
  alert: AlertItem,
  t: (key: string, params?: Record<string, string | number>) => string,
): string {
  if (alert.code === "ANOMALY_ACTIVE" || alert.code === "ANOMALY_EVENT") {
    const rawLabel = normalizeTinyMlLabel(alert.details?.label);
    const labelName =
      typeof alert.details?.label_name === "string"
        ? alert.details.label_name
        : getTinyMlLabelName(rawLabel);
    if (rawLabel !== null && rawLabel !== 0 && labelName) {
      const categoryLabel = t(`tinyml.labels.${labelName}`);
      if (categoryLabel !== `tinyml.labels.${labelName}`) {
        return `${categoryLabel} (${labelName} · #${rawLabel})`;
      }
      return `${labelName} (#${rawLabel})`;
    }
  }
  const translatedCode = t(`notifications.codes.${alert.code}`);
  return translatedCode !== `notifications.codes.${alert.code}`
    ? translatedCode
    : alert.message;
}

export function evaluateThresholdAlerts(
  stations: StationSummary[],
  thresholds: ThresholdPrefs,
): AlertItem[] {
  const localAlerts: AlertItem[] = [];

  for (const station of stations) {
    const latest = station.latest;
    if (!latest) continue;

    const ts = latest.received_at ?? station.last_seen_at ?? "";

    if (latest.co2_ppm !== null && latest.valid_co2 !== false) {
      if (latest.co2_ppm >= thresholds.co2Crit) {
        localAlerts.push({
          id: `local-${station.node_id}-co2-crit`,
          node_id: station.node_id,
          severity: "critical",
          code: "THRESHOLD_CO2_CRIT",
          message: `CO2 ${latest.co2_ppm} ppm >= ${thresholds.co2Crit} ppm`,
          received_at: ts,
          details: { co2_ppm: latest.co2_ppm, threshold: thresholds.co2Crit },
        });
      } else if (latest.co2_ppm >= thresholds.co2Warn) {
        localAlerts.push({
          id: `local-${station.node_id}-co2-warn`,
          node_id: station.node_id,
          severity: "warning",
          code: "THRESHOLD_CO2_WARN",
          message: `CO2 ${latest.co2_ppm} ppm >= ${thresholds.co2Warn} ppm`,
          received_at: ts,
          details: { co2_ppm: latest.co2_ppm, threshold: thresholds.co2Warn },
        });
      }
    }

    if (latest.temperature_c !== null && latest.valid_th !== false) {
      if (latest.temperature_c < thresholds.tempMin) {
        localAlerts.push({
          id: `local-${station.node_id}-temp-low`,
          node_id: station.node_id,
          severity: "warning",
          code: "THRESHOLD_TEMP_LOW",
          message: `Temp ${latest.temperature_c}°C < ${thresholds.tempMin}°C`,
          received_at: ts,
          details: { temperature_c: latest.temperature_c, threshold: thresholds.tempMin },
        });
      } else if (latest.temperature_c > thresholds.tempMax) {
        localAlerts.push({
          id: `local-${station.node_id}-temp-high`,
          node_id: station.node_id,
          severity: "warning",
          code: "THRESHOLD_TEMP_HIGH",
          message: `Temp ${latest.temperature_c}°C > ${thresholds.tempMax}°C`,
          received_at: ts,
          details: { temperature_c: latest.temperature_c, threshold: thresholds.tempMax },
        });
      }
    }

    if (latest.humidity_rh !== null && latest.valid_th !== false) {
      if (latest.humidity_rh < thresholds.rhMin) {
        localAlerts.push({
          id: `local-${station.node_id}-rh-low`,
          node_id: station.node_id,
          severity: "info",
          code: "THRESHOLD_RH_LOW",
          message: `Humidity ${latest.humidity_rh}% < ${thresholds.rhMin}%`,
          received_at: ts,
          details: { humidity_rh: latest.humidity_rh, threshold: thresholds.rhMin },
        });
      } else if (latest.humidity_rh > thresholds.rhMax) {
        localAlerts.push({
          id: `local-${station.node_id}-rh-high`,
          node_id: station.node_id,
          severity: "info",
          code: "THRESHOLD_RH_HIGH",
          message: `Humidity ${latest.humidity_rh}% > ${thresholds.rhMax}%`,
          received_at: ts,
          details: { humidity_rh: latest.humidity_rh, threshold: thresholds.rhMax },
        });
      }
    }
  }

  return localAlerts;
}

function toTimestampMs(value: string | number): number {
  if (typeof value === "number") {
    return value > 1e12 ? value : value * 1000;
  }
  const parsed = Date.parse(value);
  return Number.isNaN(parsed) ? 0 : parsed;
}

export function mergeAlerts(
  serverAlerts: AlertItem[],
  stations: StationSummary[],
  thresholds: ThresholdPrefs,
): AlertItem[] {
  const localAlerts = evaluateThresholdAlerts(stations, thresholds);
  const byId = new Map<string, AlertItem>();
  for (const item of [...localAlerts, ...serverAlerts]) {
    if (!byId.has(item.id)) {
      byId.set(item.id, item);
    }
  }
  return Array.from(byId.values()).sort(
    (a, b) => toTimestampMs(b.received_at) - toTimestampMs(a.received_at),
  );
}

export function formatTimestamp(value: string | number | null | undefined, locale = "en"): string {
  if (value === null || value === undefined || value === "") {
    return "—";
  }
  const ms = typeof value === "number" ? (value > 1e12 ? value : value * 1000) : Date.parse(value);
  if (Number.isNaN(ms)) {
    return String(value);
  }
  return new Intl.DateTimeFormat(locale === "vi" ? "vi-VN" : "en-GB", {
    dateStyle: "short",
    timeStyle: "medium",
  }).format(new Date(ms));
}
