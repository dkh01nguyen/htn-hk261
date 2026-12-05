import { useMemo } from "react";
import { Link } from "react-router-dom";
import type { EChartsCoreOption } from "echarts";
import { Drop, Thermometer, WifiHigh, Wind } from "@phosphor-icons/react";
import { useStationTelemetryQuery } from "../../api/queries";
import type { StationSummary, TelemetryPoint } from "../../api/types";
import { usePrefs, type ThresholdPrefs } from "../../context/PrefsContext";
import { ChartCanvas, getChartThemeTokens } from "../ui/ChartCanvas";
import { SkeletonLine } from "../ui/Skeleton";
import type { WidgetInstance } from "./WidgetRegistry";

export interface TelemetryWidgetProps {
  widget: WidgetInstance;
  stations: StationSummary[];
  loading?: boolean;
}

type BadgeTone = "ok" | "warn" | "danger" | "info" | "neutral";

function toTimestampMs(value: string | number): number {
  if (typeof value === "number") {
    return value > 1e12 ? value : value * 1000;
  }
  const parsed = Date.parse(value);
  return Number.isNaN(parsed) ? 0 : parsed;
}

function formatChartTime(value: string | number, locale: string, range: string): string {
  const ms = toTimestampMs(value);
  if (!ms) return String(value);
  const loc = locale === "vi" ? "vi-VN" : "en-GB";
  if (range === "7d") {
    return new Intl.DateTimeFormat(loc, {
      month: "2-digit",
      day: "2-digit",
      hour: "2-digit",
      minute: "2-digit",
    }).format(new Date(ms));
  }
  return new Intl.DateTimeFormat(loc, {
    hour: "2-digit",
    minute: "2-digit",
  }).format(new Date(ms));
}

function computeAverage(values: number[]): number | null {
  if (values.length === 0) return null;
  const total = values.reduce((sum, v) => sum + v, 0);
  return total / values.length;
}

interface KpiSnapshot {
  value: number | null;
  scopeLabel: string;
  sampleCount: number;
}

function extractKpiSnapshot(
  type: "kpi_co2" | "kpi_temp" | "kpi_humidity" | "kpi_rssi",
  stations: StationSummary[],
  stationId: string | undefined,
  fleetLabel: string,
): KpiSnapshot {
  if (stationId) {
    const match = stations.find((s) => s.node_id === stationId);
    const latest = match?.latest;
    if (!latest) {
      return { value: null, scopeLabel: stationId, sampleCount: 0 };
    }
    if (type === "kpi_co2") {
      const valid = latest.co2_ppm !== null && latest.valid_co2 !== false;
      return { value: valid ? latest.co2_ppm : null, scopeLabel: stationId, sampleCount: valid ? 1 : 0 };
    }
    if (type === "kpi_temp") {
      const valid = latest.temperature_c !== null && latest.valid_th !== false;
      return { value: valid ? latest.temperature_c : null, scopeLabel: stationId, sampleCount: valid ? 1 : 0 };
    }
    if (type === "kpi_humidity") {
      const valid = latest.humidity_rh !== null && latest.valid_th !== false;
      return { value: valid ? latest.humidity_rh : null, scopeLabel: stationId, sampleCount: valid ? 1 : 0 };
    }
    return {
      value: latest.rssi ?? null,
      scopeLabel: stationId,
      sampleCount: latest.rssi !== null ? 1 : 0,
    };
  }

  const values: number[] = [];
  for (const station of stations) {
    const latest = station.latest;
    if (!latest) continue;
    if (type === "kpi_co2" && latest.co2_ppm !== null && latest.valid_co2 !== false) {
      values.push(latest.co2_ppm);
    } else if (type === "kpi_temp" && latest.temperature_c !== null && latest.valid_th !== false) {
      values.push(latest.temperature_c);
    } else if (type === "kpi_humidity" && latest.humidity_rh !== null && latest.valid_th !== false) {
      values.push(latest.humidity_rh);
    } else if (type === "kpi_rssi" && latest.rssi !== null) {
      values.push(latest.rssi);
    }
  }

  return {
    value: computeAverage(values),
    scopeLabel: fleetLabel,
    sampleCount: values.length,
  };
}

function getKpiTone(
  type: "kpi_co2" | "kpi_temp" | "kpi_humidity" | "kpi_rssi",
  value: number | null,
  thresholds: ThresholdPrefs,
): BadgeTone {
  if (value === null) return "neutral";
  if (type === "kpi_co2") {
    if (value >= thresholds.co2Crit) return "danger";
    if (value >= thresholds.co2Warn) return "warn";
    return "ok";
  }
  if (type === "kpi_temp") {
    if (value < thresholds.tempMin || value > thresholds.tempMax) return "warn";
    return "ok";
  }
  if (type === "kpi_humidity") {
    if (value < thresholds.rhMin || value > thresholds.rhMax) return "info";
    return "ok";
  }
  if (value >= -65) return "ok";
  if (value >= -80) return "warn";
  return "danger";
}

function getToneColor(tone: BadgeTone): string {
  switch (tone) {
    case "danger":
      return "var(--danger)";
    case "warn":
      return "var(--warn)";
    case "info":
      return "var(--info)";
    case "ok":
      return "var(--ok)";
    default:
      return "var(--text-primary)";
  }
}

export function KpiTelemetryWidget({ widget, stations, loading = false }: TelemetryWidgetProps) {
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";
  const kpiType = widget.type as "kpi_co2" | "kpi_temp" | "kpi_humidity" | "kpi_rssi";

  const fleetLabel = isVi ? "Trung bình toàn mạng" : "Fleet average";
  const snapshot = useMemo(
    () => extractKpiSnapshot(kpiType, stations, widget.config.stationId, fleetLabel),
    [kpiType, stations, widget.config.stationId, fleetLabel],
  );

  const tone = getKpiTone(kpiType, snapshot.value, prefs.thresholds);

  const meta = useMemo(() => {
    switch (kpiType) {
      case "kpi_co2":
        return {
          Icon: Wind,
          unit: t("common.ppm"),
          formatted: snapshot.value !== null ? Math.round(snapshot.value).toLocaleString() : t("common.unknown"),
          thresholdHint: `${prefs.thresholds.co2Warn} / ${prefs.thresholds.co2Crit} ${t("common.ppm")}`,
        };
      case "kpi_temp":
        return {
          Icon: Thermometer,
          unit: t("common.celsius"),
          formatted: snapshot.value !== null ? snapshot.value.toFixed(1) : t("common.unknown"),
          thresholdHint: `${prefs.thresholds.tempMin}–${prefs.thresholds.tempMax} ${t("common.celsius")}`,
        };
      case "kpi_humidity":
        return {
          Icon: Drop,
          unit: t("common.percent"),
          formatted: snapshot.value !== null ? snapshot.value.toFixed(1) : t("common.unknown"),
          thresholdHint: `${prefs.thresholds.rhMin}–${prefs.thresholds.rhMax}${t("common.percent")}`,
        };
      case "kpi_rssi":
        return {
          Icon: WifiHigh,
          unit: t("common.dbm"),
          formatted: snapshot.value !== null ? Math.round(snapshot.value).toString() : t("common.unknown"),
          thresholdHint: isVi ? "Tốt ≥ -65 dBm" : "Good ≥ -65 dBm",
        };
    }
  }, [kpiType, snapshot.value, prefs.thresholds, t, isVi]);

  if (loading) {
    return (
      <div style={{ display: "grid", gap: "0.65rem" }} aria-busy="true">
        <SkeletonLine width="55%" height="2rem" />
        <SkeletonLine width="75%" height="0.95rem" />
      </div>
    );
  }

  const toneLabel =
    tone === "ok"
      ? t("common.healthy")
      : tone === "danger"
        ? t("notifications.severity.critical")
        : tone === "warn"
          ? t("notifications.severity.warning")
          : tone === "info"
            ? t("notifications.severity.info")
            : t("common.unknown");

  const Icon = meta.Icon;

  return (
    <div
      style={{
        display: "flex",
        flexDirection: "column",
        justifyContent: "space-between",
        gap: "0.55rem",
        height: "100%",
      }}
    >
      <div style={{ display: "flex", alignItems: "baseline", justifyContent: "space-between", gap: "0.5rem" }}>
        <div style={{ display: "flex", alignItems: "baseline", gap: "0.35rem" }}>
          <span
            className="tabular"
            style={{
              fontSize: "clamp(1.45rem, 2.5vw, 1.9rem)",
              fontWeight: 700,
              lineHeight: 1.1,
              color: getToneColor(tone),
            }}
          >
            {meta.formatted}
          </span>
          {snapshot.value !== null ? (
            <span style={{ fontSize: "0.85rem", color: "var(--text-secondary)", fontWeight: 600 }}>
              {meta.unit}
            </span>
          ) : null}
        </div>
        <Icon size={20} weight="duotone" style={{ color: getToneColor(tone), flexShrink: 0 }} aria-hidden="true" />
      </div>

      <div
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "center",
          justifyContent: "space-between",
          gap: "0.4rem",
          fontSize: "0.78rem",
          color: "var(--text-muted)",
        }}
      >
        <span className={`badge badge--${tone}`}>{toneLabel}</span>
        <span className="tabular" style={{ overflow: "hidden", textOverflow: "ellipsis", whiteSpace: "nowrap" }}>
          {snapshot.scopeLabel} · {meta.thresholdHint}
        </span>
      </div>
    </div>
  );
}

export function ChartTimeseriesWidget({ widget, stations }: TelemetryWidgetProps) {
  const { prefs, resolvedTheme, t } = usePrefs();
  const isVi = prefs.language === "vi";

  const defaultStation =
    stations.find((s) => s.online && s.record_count > 0) ??
    stations.find((s) => s.record_count > 0) ??
    stations[0];
  const targetStationId = widget.config.stationId || defaultStation?.node_id || "";
  const range = widget.config.range ?? "24h";
  const sensor = widget.config.sensor ?? "all";
  const refetchMs = prefs.refreshMs > 0 ? prefs.refreshMs : false;

  const telemetryQuery = useStationTelemetryQuery(
    targetStationId,
    { range, limit: 300 },
    refetchMs,
  );

  const sortedPoints = useMemo<TelemetryPoint[]>(() => {
    const pts = telemetryQuery.data?.points ?? [];
    return [...pts].sort(
      (a, b) => toTimestampMs(a.received_at) - toTimestampMs(b.received_at),
    );
  }, [telemetryQuery.data?.points]);

  const option = useMemo<EChartsCoreOption | null>(() => {
    if (!targetStationId || sortedPoints.length === 0) {
      return null;
    }
    const tokens = getChartThemeTokens(resolvedTheme);
    const categories = sortedPoints.map((p) =>
      formatChartTime(p.received_at, prefs.language, range),
    );

    const co2Data = sortedPoints.map((p) =>
      p.valid_co2 !== false && p.co2_ppm !== null ? p.co2_ppm : null,
    );
    const tempData = sortedPoints.map((p) =>
      p.valid_th !== false && p.temperature_c !== null ? p.temperature_c : null,
    );
    const rhData = sortedPoints.map((p) =>
      p.valid_th !== false && p.humidity_rh !== null ? p.humidity_rh : null,
    );

    const co2Name = `${t("stations.columns.co2")} (${t("common.ppm")})`;
    const tempName = `${t("stations.columns.temperature")} (${t("common.celsius")})`;
    const rhName = `${t("stations.columns.humidity")} (${t("common.percent")})`;

    const series: Record<string, unknown>[] = [];
    const yAxis: Record<string, unknown>[] = [];

    if (sensor === "all" || sensor === "co2") {
      yAxis.push({
        type: "value",
        name: t("common.ppm"),
        nameTextStyle: { color: tokens.textColor, fontSize: 11 },
        axisLabel: { color: tokens.textColor },
        splitLine: { lineStyle: { color: tokens.splitLineColor } },
        axisLine: { lineStyle: { color: tokens.axisLineColor } },
      });
      series.push({
        name: co2Name,
        type: "line",
        yAxisIndex: 0,
        smooth: prefs.chartSmooth,
        showSymbol: false,
        data: co2Data,
        lineStyle: { width: 2.2, color: tokens.accent },
        itemStyle: { color: tokens.accent },
        areaStyle:
          sensor === "co2"
            ? { color: tokens.accent, opacity: 0.14 }
            : undefined,
        markLine:
          sensor === "co2"
            ? {
                silent: true,
                symbol: "none",
                label: { formatter: "{b}: {c}", position: "insideEndTop", color: tokens.textColor, fontSize: 10 },
                data: [
                  {
                    name: isVi ? "Cảnh báo" : "Warn",
                    yAxis: prefs.thresholds.co2Warn,
                    lineStyle: { color: tokens.warn, type: "dashed" },
                  },
                  {
                    name: isVi ? "Nguy hiểm" : "Crit",
                    yAxis: prefs.thresholds.co2Crit,
                    lineStyle: { color: tokens.danger, type: "dashed" },
                  },
                ],
              }
            : undefined,
      });
    }

    if (sensor === "all" || sensor === "temp" || sensor === "rh") {
      const climateAxisIndex = sensor === "all" ? 1 : 0;
      yAxis.push({
        type: "value",
        name:
          sensor === "temp"
            ? t("common.celsius")
            : sensor === "rh"
              ? t("common.percent")
              : `${t("common.celsius")} / ${t("common.percent")}`,
        nameTextStyle: { color: tokens.textColor, fontSize: 11 },
        axisLabel: { color: tokens.textColor },
        splitLine:
          climateAxisIndex === 0
            ? { lineStyle: { color: tokens.splitLineColor } }
            : { show: false },
        axisLine: { lineStyle: { color: tokens.axisLineColor } },
      });

      if (sensor === "all" || sensor === "temp") {
        series.push({
          name: tempName,
          type: "line",
          yAxisIndex: climateAxisIndex,
          smooth: prefs.chartSmooth,
          showSymbol: false,
          data: tempData,
          lineStyle: { width: 2, color: tokens.warn },
          itemStyle: { color: tokens.warn },
        });
      }

      if (sensor === "all" || sensor === "rh") {
        series.push({
          name: rhName,
          type: "line",
          yAxisIndex: climateAxisIndex,
          smooth: prefs.chartSmooth,
          showSymbol: false,
          data: rhData,
          lineStyle: { width: 2, color: tokens.info },
          itemStyle: { color: tokens.info },
        });
      }
    }

    return {
      grid: { top: 48, right: sensor === "all" ? 48 : 20, bottom: 28, left: 48 },
      tooltip: {
        trigger: "axis",
        backgroundColor: tokens.tooltipBg,
        borderColor: tokens.tooltipBorder,
        textStyle: { color: tokens.titleColor },
      },
      legend: {
        type: "scroll",
        top: 0,
        textStyle: { color: tokens.textColor, fontSize: 11 },
      },
      xAxis: {
        type: "category",
        boundaryGap: false,
        data: categories,
        axisLabel: { color: tokens.textColor, fontSize: 11 },
        axisLine: { lineStyle: { color: tokens.axisLineColor } },
      },
      yAxis,
      series,
    };
  }, [
    targetStationId,
    sortedPoints,
    resolvedTheme,
    prefs.language,
    prefs.chartSmooth,
    prefs.thresholds.co2Warn,
    prefs.thresholds.co2Crit,
    range,
    sensor,
    t,
    isVi,
  ]);

  return (
    <div style={{ display: "grid", gap: "0.55rem", height: "100%" }}>
      <div
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "center",
          justifyContent: "space-between",
          gap: "0.45rem",
          fontSize: "0.8rem",
          color: "var(--text-secondary)",
        }}
      >
        <div style={{ display: "flex", alignItems: "center", gap: "0.4rem", flexWrap: "wrap" }}>
          {targetStationId ? (
            <Link
              to={`/station/${encodeURIComponent(targetStationId)}`}
              className="badge badge--info tabular"
            >
              {targetStationId}
            </Link>
          ) : (
            <span className="badge badge--neutral">{t("app.noData")}</span>
          )}
          <span className="badge badge--neutral tabular">{t(`stationDetail.ranges.${range}`)}</span>
        </div>
        {telemetryQuery.isError ? (
          <button
            type="button"
            className="btn btn--sm"
            onClick={() => void telemetryQuery.refetch()}
          >
            {t("app.retry")}
          </button>
        ) : (
          <span className="tabular" style={{ color: "var(--text-muted)" }}>
            {sortedPoints.length} {isVi ? "mẫu" : "pts"}
          </span>
        )}
      </div>

      <ChartCanvas
        option={option}
        height={250}
        loading={telemetryQuery.isLoading}
        ariaLabel={
          targetStationId
            ? `${t("stationDetail.telemetryCharts")} (${targetStationId})`
            : t("stationDetail.telemetryCharts")
        }
        emptyText={
          targetStationId
            ? t("app.noData")
            : isVi
              ? "Chưa có trạm nào để hiển thị"
              : "No station available for chart"
        }
      />
    </div>
  );
}
