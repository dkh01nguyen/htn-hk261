import { useId, useMemo, useState } from "react";
import { Link, useParams } from "react-router-dom";
import * as echarts from "echarts";
import type { EChartsCoreOption } from "echarts";
import {
  ArrowLeft,
  ArrowsClockwise,
  CheckCircle,
  Cpu,
  DownloadSimple,
  Drop,
  Thermometer,
  Warning,
  WifiHigh,
  WifiSlash,
  Wind,
} from "@phosphor-icons/react";
import { ApiError, buildStationExportUrl } from "../api/client";
import {
  useAlertsQuery,
  useStationDetailQuery,
  useStationStatusQuery,
  useStationTelemetryQuery,
} from "../api/queries";
import type { StatusEvent, TimeRangeKey } from "../api/types";
import { AlertBanner } from "../components/ui/AlertBanner";
import { ChartCanvas, getChartThemeTokens } from "../components/ui/ChartCanvas";
import { DataTable, type DataTableColumn } from "../components/ui/DataTable";
import { SkeletonCard, SkeletonLine } from "../components/ui/Skeleton";
import { usePrefs } from "../context/PrefsContext";
import { formatAlertTitle, formatTimestamp, mergeAlerts } from "../utils/alerts";
import { getTinyMlStatus } from "../utils/tinyml";

const TIME_RANGES: ReadonlyArray<TimeRangeKey> = [
  "1h",
  "6h",
  "24h",
  "7d",
  "30d",
  "all",
];

function toTimestampMs(value: string | number | null | undefined): number {
  if (value === null || value === undefined || value === "") return 0;
  if (typeof value === "number") {
    return value > 1e12 ? value : value * 1000;
  }
  const parsed = Date.parse(value);
  return Number.isNaN(parsed) ? 0 : parsed;
}

function formatUptime(seconds: number | null | undefined): string {
  if (seconds === null || seconds === undefined || !Number.isFinite(seconds) || seconds < 0) {
    return "—";
  }
  const total = Math.floor(seconds);
  const hours = Math.floor(total / 3600);
  const minutes = Math.floor((total % 3600) / 60);
  const secs = total % 60;
  return `${hours}h ${minutes}m ${secs}s`;
}

function formatStat(value: number | null | undefined, digits: number): string {
  if (value === null || value === undefined || !Number.isFinite(value)) {
    return "—";
  }
  return digits === 0 ? String(Math.round(value)) : value.toFixed(digits);
}

/**
 * Station detail view (`/station/:id`) with multi-range ECharts trends,
 * 24-hour aggregations, merged alerts, status history, and CSV/JSON export.
 */
export function StationDetailPage() {
  const { id = "" } = useParams<{ id: string }>();
  const { prefs, resolvedTheme, t } = usePrefs();
  const exportRangeId = useId();
  const includeStatusId = useId();

  const [range, setRange] = useState<TimeRangeKey>("24h");
  const [exportRange, setExportRange] = useState<TimeRangeKey>("24h");
  const [includeStatus, setIncludeStatus] = useState(true);

  const refetchMs = prefs.refreshMs > 0 ? prefs.refreshMs : false;
  const detailQuery = useStationDetailQuery(id, refetchMs);
  const telemetryQuery = useStationTelemetryQuery(id, { range, limit: 1000 }, refetchMs);
  const statusQuery = useStationStatusQuery(id, 100, refetchMs);
  const alertsQuery = useAlertsQuery({ node_id: id, range }, refetchMs);

  const detail = detailQuery.data;
  const isVi = prefs.language === "vi";

  const isNotFound =
    !id ||
    (detailQuery.isError &&
      detailQuery.error instanceof ApiError &&
      detailQuery.error.status === 404);

  const mergedAlerts = useMemo(() => {
    const serverAlerts = alertsQuery.data?.items ?? [];
    const stationList = detail ? [detail] : [];
    return mergeAlerts(serverAlerts, stationList, prefs.thresholds);
  }, [alertsQuery.data?.items, detail, prefs.thresholds]);

  const co2ChartOption = useMemo<EChartsCoreOption | null>(() => {
    const points = telemetryQuery.data?.points ?? [];
    const seriesData: Array<[number, number]> = [];
    for (const pt of points) {
      if (pt.valid_co2 === false || pt.co2_ppm === null || !Number.isFinite(pt.co2_ppm)) {
        continue;
      }
      const ms = toTimestampMs(pt.received_at);
      if (ms > 0) {
        seriesData.push([ms, pt.co2_ppm]);
      }
    }
    if (seriesData.length === 0) return null;

    const tokens = getChartThemeTokens(resolvedTheme);
    return {
      grid: { left: 56, right: 24, top: 32, bottom: 32 },
      tooltip: {
        trigger: "axis",
        backgroundColor: tokens.tooltipBg,
        borderColor: tokens.tooltipBorder,
        textStyle: { color: tokens.titleColor },
      },
      xAxis: {
        type: "time",
        axisLine: { lineStyle: { color: tokens.axisLineColor } },
        axisLabel: { color: tokens.textColor },
      },
      yAxis: {
        type: "value",
        name: "ppm",
        nameTextStyle: { color: tokens.textColor },
        axisLine: { lineStyle: { color: tokens.axisLineColor } },
        axisLabel: { color: tokens.textColor },
        splitLine: { lineStyle: { color: tokens.splitLineColor } },
      },
      series: [
        {
          name: "CO2 (ppm)",
          type: "line",
          smooth: prefs.chartSmooth,
          showSymbol: seriesData.length <= 40,
          symbolSize: 5,
          data: seriesData,
          lineStyle: { width: 2.5, color: tokens.accent },
          itemStyle: { color: tokens.accent },
          areaStyle: {
            color: new echarts.graphic.LinearGradient(0, 0, 0, 1, [
              { offset: 0, color: resolvedTheme === "dark" ? "rgba(34, 197, 94, 0.34)" : "rgba(21, 128, 61, 0.28)" },
              { offset: 1, color: "rgba(34, 197, 94, 0.02)" },
            ]),
          },
          markLine: {
            silent: true,
            symbol: "none",
            label: { formatter: "{b}: {c}", position: "insideEndTop", color: tokens.textColor, fontSize: 11 },
            data: [
              {
                name: t("notifications.severity.warning"),
                yAxis: prefs.thresholds.co2Warn,
                lineStyle: { color: tokens.warn, type: "dashed" },
              },
              {
                name: t("notifications.severity.critical"),
                yAxis: prefs.thresholds.co2Crit,
                lineStyle: { color: tokens.danger, type: "dashed" },
              },
            ],
          },
        },
      ],
    };
  }, [
    telemetryQuery.data?.points,
    resolvedTheme,
    prefs.chartSmooth,
    prefs.thresholds.co2Warn,
    prefs.thresholds.co2Crit,
    t,
  ]);

  const climateChartOption = useMemo<EChartsCoreOption | null>(() => {
    const points = telemetryQuery.data?.points ?? [];
    const tempData: Array<[number, number]> = [];
    const rhData: Array<[number, number]> = [];

    for (const pt of points) {
      if (pt.valid_th === false) continue;
      const ms = toTimestampMs(pt.received_at);
      if (ms <= 0) continue;
      if (pt.temperature_c !== null && Number.isFinite(pt.temperature_c)) {
        tempData.push([ms, pt.temperature_c]);
      }
      if (pt.humidity_rh !== null && Number.isFinite(pt.humidity_rh)) {
        rhData.push([ms, pt.humidity_rh]);
      }
    }
    if (tempData.length === 0 && rhData.length === 0) return null;

    const tokens = getChartThemeTokens(resolvedTheme);
    const tempLabel = `${t("stations.columns.temperature")} (°C)`;
    const rhLabel = `${t("stations.columns.humidity")} (%)`;

    return {
      grid: { left: 48, right: 48, top: 40, bottom: 32 },
      legend: {
        top: 4,
        textStyle: { color: tokens.textColor },
      },
      tooltip: {
        trigger: "axis",
        backgroundColor: tokens.tooltipBg,
        borderColor: tokens.tooltipBorder,
        textStyle: { color: tokens.titleColor },
      },
      xAxis: {
        type: "time",
        axisLine: { lineStyle: { color: tokens.axisLineColor } },
        axisLabel: { color: tokens.textColor },
      },
      yAxis: [
        {
          type: "value",
          name: "°C",
          nameTextStyle: { color: tokens.textColor },
          axisLine: { lineStyle: { color: tokens.axisLineColor } },
          axisLabel: { color: tokens.textColor },
          splitLine: { lineStyle: { color: tokens.splitLineColor } },
        },
        {
          type: "value",
          name: "%RH",
          min: 0,
          max: 100,
          nameTextStyle: { color: tokens.textColor },
          axisLine: { lineStyle: { color: tokens.axisLineColor } },
          axisLabel: { color: tokens.textColor },
          splitLine: { show: false },
        },
      ],
      series: [
        {
          name: tempLabel,
          type: "line",
          yAxisIndex: 0,
          smooth: prefs.chartSmooth,
          showSymbol: tempData.length <= 40,
          symbolSize: 5,
          data: tempData,
          lineStyle: { width: 2.2, color: tokens.warn },
          itemStyle: { color: tokens.warn },
        },
        {
          name: rhLabel,
          type: "line",
          yAxisIndex: 1,
          smooth: prefs.chartSmooth,
          showSymbol: rhData.length <= 40,
          symbolSize: 5,
          data: rhData,
          lineStyle: { width: 2.2, color: tokens.info },
          itemStyle: { color: tokens.info },
        },
      ],
    };
  }, [telemetryQuery.data?.points, resolvedTheme, prefs.chartSmooth, t]);

  const statusColumns = useMemo<DataTableColumn<StatusEvent>[]>(
    () => [
      {
        key: "received_at",
        header: t("stations.columns.lastSeen"),
        sortable: true,
        sortType: "date",
        sortValue: (row) => row.received_at,
        render: (row) => (
          <span className="tabular">{formatTimestamp(row.received_at, prefs.language)}</span>
        ),
      },
      {
        key: "online",
        header: t("stations.columns.status"),
        sortable: true,
        sortType: "text",
        sortValue: (row) => (row.online ? "online" : "offline"),
        render: (row) => (
          <span className={`badge ${row.online ? "badge--ok" : "badge--danger"}`}>
            {row.online ? t("common.online") : t("common.offline")}
          </span>
        ),
      },
      {
        key: "ip",
        header: t("stationDetail.ipAddress"),
        sortable: true,
        sortType: "text",
        sortValue: (row) => row.ip ?? "",
        render: (row) => <span className="tabular">{row.ip ?? t("common.unknown")}</span>,
      },
      {
        key: "fw",
        header: t("stationDetail.firmware"),
        sortable: true,
        sortType: "text",
        sortValue: (row) => row.fw ?? "",
        render: (row) => <span className="tabular">{row.fw ?? t("common.unknown")}</span>,
      },
      {
        key: "retained",
        header: "MQTT",
        sortable: false,
        render: (row) => (
          <span className={`badge ${row.retained ? "badge--neutral" : "badge--info"}`}>
            {row.retained ? t("common.retained") : t("common.live")}
          </span>
        ),
      },
    ],
    [prefs.language, t],
  );

  const handleRangeChange = (nextRange: TimeRangeKey) => {
    setRange(nextRange);
    setExportRange(nextRange);
  };

  const handleRefreshAll = () => {
    void detailQuery.refetch();
    void telemetryQuery.refetch();
    void statusQuery.refetch();
    void alertsQuery.refetch();
  };

  if (isNotFound) {
    return (
      <section
        className="glass-card"
        style={{
          maxInlineSize: "620px",
          marginInline: "auto",
          display: "grid",
          gap: "1rem",
          textAlign: "center",
          padding: "2rem",
        }}
      >
        <div
          className="tabular"
          style={{ fontSize: "2.5rem", fontWeight: 800, color: "var(--accent)" }}
        >
          404
        </div>
        <h1 style={{ margin: 0, fontSize: "1.5rem" }}>{t("stationDetail.notFound")}</h1>
        <p style={{ margin: 0, color: "var(--text-secondary)" }}>
          {t("errors.notFoundDesc")}
        </p>
        <div
          style={{
            display: "flex",
            flexWrap: "wrap",
            justifyContent: "center",
            gap: "0.75rem",
          }}
        >
          <Link to="/station" className="btn btn--primary">
            <ArrowLeft size={16} weight="bold" aria-hidden="true" />
            <span>{t("stationDetail.backToList")}</span>
          </Link>
          <Link to="/home" className="btn">
            <span>{t("errors.backHome")}</span>
          </Link>
        </div>
      </section>
    );
  }

  if (detailQuery.isLoading) {
    return (
      <div style={{ display: "grid", gap: "1.25rem" }} aria-busy="true">
        <SkeletonCard height={140} />
        <div
          style={{
            display: "grid",
            gridTemplateColumns: "repeat(auto-fit, minmax(220px, 1fr))",
            gap: "1rem",
          }}
        >
          <SkeletonCard height={130} />
          <SkeletonCard height={130} />
          <SkeletonCard height={130} />
        </div>
        <SkeletonCard height={300} />
      </div>
    );
  }

  if (detailQuery.isError || !detail) {
    return (
      <AlertBanner
        variant="critical"
        title={t("app.errorTitle")}
        description={detailQuery.error?.message ?? t("app.noData")}
        action={
          <button type="button" className="btn btn--sm" onClick={handleRefreshAll}>
            {t("app.retry")}
          </button>
        }
      />
    );
  }

  const latest = detail.latest;
  const co2Val = latest?.co2_ppm ?? null;
  const tempVal = latest?.temperature_c ?? null;
  const rhVal = latest?.humidity_rh ?? null;

  const co2Status =
    co2Val === null
      ? "neutral"
      : co2Val >= prefs.thresholds.co2Crit
        ? "danger"
        : co2Val >= prefs.thresholds.co2Warn
          ? "warn"
          : "ok";

  const tempOutOfRange =
    tempVal !== null &&
    (tempVal < prefs.thresholds.tempMin || tempVal > prefs.thresholds.tempMax);

  const rhOutOfRange =
    rhVal !== null &&
    (rhVal < prefs.thresholds.rhMin || rhVal > prefs.thresholds.rhMax);

  const tinyml = getTinyMlStatus(latest);

  return (
    <div style={{ display: "grid", gap: "1.25rem" }}>
      {/* Header Card */}
      <section className="glass-card" style={{ display: "grid", gap: "1rem" }}>
        <div
          style={{
            display: "flex",
            flexWrap: "wrap",
            alignItems: "center",
            justifyContent: "space-between",
            gap: "0.75rem",
          }}
        >
          <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "0.75rem" }}>
            <Link to="/station" className="btn btn--sm">
              <ArrowLeft size={14} weight="bold" aria-hidden="true" />
              <span>{t("stationDetail.backToList")}</span>
            </Link>
            <h1
              className="tabular"
              style={{ margin: 0, fontSize: "1.55rem", letterSpacing: "-0.02em" }}
            >
              {detail.node_id}
            </h1>
            <span className={`badge ${detail.online ? "badge--ok" : "badge--danger"}`}>
              {detail.online ? (
                <WifiHigh size={13} weight="bold" aria-hidden="true" />
              ) : (
                <WifiSlash size={13} weight="bold" aria-hidden="true" />
              )}
              <span>{detail.online ? t("common.online") : t("common.offline")}</span>
            </span>
            {detail.has_alert ? (
              <span className="badge badge--warn">
                <Warning size={13} weight="bold" aria-hidden="true" />
                <span>{t("common.alert")}</span>
              </span>
            ) : null}
          </div>

          <button
            type="button"
            className="btn btn--sm"
            onClick={handleRefreshAll}
            disabled={detailQuery.isFetching || telemetryQuery.isFetching}
          >
            <ArrowsClockwise size={14} weight="bold" aria-hidden="true" />
            <span>{t("home.refreshNow")}</span>
          </button>
        </div>

        {/* Station Metadata */}
        <div
          style={{
            display: "grid",
            gridTemplateColumns: "repeat(auto-fit, minmax(150px, 1fr))",
            gap: "0.75rem",
            padding: "0.75rem",
            borderRadius: "var(--radius-md)",
            background: "var(--surface-subtle)",
            border: "1px solid var(--border-glass)",
          }}
        >
          <div>
            <div style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
              {t("stationDetail.ipAddress")}
            </div>
            <div className="tabular" style={{ fontWeight: 600 }}>
              {detail.ip ?? t("common.unknown")}
            </div>
          </div>
          <div>
            <div style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
              {t("stationDetail.firmware")}
            </div>
            <div className="tabular" style={{ fontWeight: 600 }}>
              {detail.fw ?? t("common.unknown")}
            </div>
          </div>
          <div>
            <div style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
              {t("stations.columns.rssi")}
            </div>
            <div className="tabular" style={{ fontWeight: 600 }}>
              {latest?.rssi !== null && latest?.rssi !== undefined
                ? `${latest.rssi} ${t("common.dbm")}`
                : t("common.unknown")}
            </div>
          </div>
          <div>
            <div style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
              {t("stationDetail.uptime")}
            </div>
            <div className="tabular" style={{ fontWeight: 600 }}>
              {formatUptime(latest?.uptime_s)}
            </div>
          </div>
          <div>
            <div style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
              {t("stations.columns.lastSeen")}
            </div>
            <div className="tabular" style={{ fontWeight: 600 }}>
              {formatTimestamp(detail.last_seen_at, prefs.language)}
            </div>
          </div>
          <div>
            <div style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
              {t("stationDetail.records24h")}
            </div>
            <div className="tabular" style={{ fontWeight: 600 }}>
              {detail.stats_24h.record_count_24h.toLocaleString()}
            </div>
          </div>
        </div>

        {/* Export Controls */}
        <div
          style={{
            display: "flex",
            flexWrap: "wrap",
            alignItems: "center",
            justifyContent: "space-between",
            gap: "0.75rem",
            paddingTop: "0.25rem",
          }}
        >
          <div style={{ fontWeight: 600, fontSize: "0.9rem" }}>
            {t("stationDetail.exportData")}
          </div>
          <div
            style={{
              display: "flex",
              flexWrap: "wrap",
              alignItems: "center",
              gap: "0.75rem",
            }}
          >
            <div style={{ display: "inline-flex", alignItems: "center", gap: "0.45rem" }}>
              <label
                htmlFor={exportRangeId}
                style={{ fontSize: "0.85rem", color: "var(--text-secondary)" }}
              >
                {t("stationDetail.range")}
              </label>
              <select
                id={exportRangeId}
                className="select"
                value={exportRange}
                onChange={(event) => setExportRange(event.target.value as TimeRangeKey)}
                style={{ minBlockSize: "32px", padding: "0.2rem 0.6rem" }}
              >
                {TIME_RANGES.map((key) => (
                  <option key={key} value={key}>
                    {t(`stationDetail.ranges.${key}`)}
                  </option>
                ))}
              </select>
            </div>

            <div style={{ display: "inline-flex", alignItems: "center", gap: "0.4rem" }}>
              <input
                id={includeStatusId}
                type="checkbox"
                checked={includeStatus}
                onChange={(event) => setIncludeStatus(event.target.checked)}
              />
              <label
                htmlFor={includeStatusId}
                style={{ fontSize: "0.85rem", color: "var(--text-secondary)" }}
              >
                {t("stationDetail.includeStatus")}
              </label>
            </div>

            <div style={{ display: "inline-flex", gap: "0.45rem" }}>
              <a
                href={buildStationExportUrl(detail.node_id, {
                  format: "csv",
                  range: exportRange,
                  include_status: includeStatus,
                })}
                download
                className="btn btn--sm btn--primary"
              >
                <DownloadSimple size={14} weight="bold" aria-hidden="true" />
                <span>{t("stations.actions.exportCsv")}</span>
              </a>
              <a
                href={buildStationExportUrl(detail.node_id, {
                  format: "json",
                  range: exportRange,
                  include_status: includeStatus,
                })}
                download
                className="btn btn--sm"
              >
                <DownloadSimple size={14} weight="bold" aria-hidden="true" />
                <span>{t("stations.actions.exportJson")}</span>
              </a>
            </div>
          </div>
        </div>
      </section>

      {/* Current Sensor KPI Cards + 24h Min/Avg/Max */}
      <section
        aria-label={t("stationDetail.stats24h")}
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(auto-fit, minmax(230px, 1fr))",
          gap: "1rem",
        }}
      >
        {/* CO2 Card */}
        <div className="glass-card" style={{ display: "grid", gap: "0.6rem" }}>
          <div
            style={{
              display: "flex",
              alignItems: "center",
              justifyContent: "space-between",
              gap: "0.5rem",
            }}
          >
            <span
              style={{
                display: "inline-flex",
                alignItems: "center",
                gap: "0.4rem",
                fontWeight: 600,
                color: "var(--text-secondary)",
              }}
            >
              <Wind size={18} aria-hidden="true" />
              <span>{t("stations.columns.co2")}</span>
            </span>
            <span
              className={`badge ${
                latest?.valid_co2 === false
                  ? "badge--danger"
                  : latest?.valid_co2 === true
                    ? "badge--ok"
                    : "badge--neutral"
              }`}
            >
              {latest?.valid_co2 === false
                ? t("common.invalid")
                : latest?.valid_co2 === true
                  ? t("common.valid")
                  : t("common.unknown")}
            </span>
          </div>

          <div style={{ display: "flex", alignItems: "baseline", gap: "0.5rem" }}>
            <span
              className="tabular"
              style={{
                fontSize: "2rem",
                fontWeight: 800,
                color:
                  co2Status === "danger"
                    ? "var(--danger)"
                    : co2Status === "warn"
                      ? "var(--warn)"
                      : co2Status === "ok"
                        ? "var(--ok)"
                        : "var(--text-muted)",
              }}
            >
              {co2Val !== null ? Math.round(co2Val) : "—"}
            </span>
            <span style={{ color: "var(--text-muted)", fontSize: "0.9rem" }}>
              {t("common.ppm")}
            </span>
            {co2Status === "danger" || co2Status === "warn" ? (
              <span className={`badge badge--${co2Status}`}>
                {co2Status === "danger"
                  ? t("notifications.severity.critical")
                  : t("notifications.severity.warning")}
              </span>
            ) : null}
          </div>

          <div
            className="tabular"
            style={{ fontSize: "0.8rem", color: "var(--text-secondary)" }}
          >
            {t("stationDetail.minAvgMax")} (24h):{" "}
            <strong>
              {formatStat(detail.stats_24h.co2_min, 0)} /{" "}
              {formatStat(detail.stats_24h.co2_avg, 0)} /{" "}
              {formatStat(detail.stats_24h.co2_max, 0)}
            </strong>{" "}
            {t("common.ppm")}
          </div>
        </div>

        {/* Temperature Card */}
        <div className="glass-card" style={{ display: "grid", gap: "0.6rem" }}>
          <div
            style={{
              display: "flex",
              alignItems: "center",
              justifyContent: "space-between",
              gap: "0.5rem",
            }}
          >
            <span
              style={{
                display: "inline-flex",
                alignItems: "center",
                gap: "0.4rem",
                fontWeight: 600,
                color: "var(--text-secondary)",
              }}
            >
              <Thermometer size={18} aria-hidden="true" />
              <span>{t("stations.columns.temperature")}</span>
            </span>
            <span
              className={`badge ${
                latest?.valid_th === false
                  ? "badge--danger"
                  : latest?.valid_th === true
                    ? "badge--ok"
                    : "badge--neutral"
              }`}
            >
              {latest?.valid_th === false
                ? t("common.invalid")
                : latest?.valid_th === true
                  ? t("common.valid")
                  : t("common.unknown")}
            </span>
          </div>

          <div style={{ display: "flex", alignItems: "baseline", gap: "0.5rem" }}>
            <span
              className="tabular"
              style={{
                fontSize: "2rem",
                fontWeight: 800,
                color:
                  tempVal === null
                    ? "var(--text-muted)"
                    : tempOutOfRange
                      ? "var(--warn)"
                      : "var(--ok)",
              }}
            >
              {tempVal !== null ? tempVal.toFixed(1) : "—"}
            </span>
            <span style={{ color: "var(--text-muted)", fontSize: "0.9rem" }}>
              {t("common.celsius")}
            </span>
            {tempOutOfRange ? (
              <span className="badge badge--warn">{t("notifications.severity.warning")}</span>
            ) : null}
          </div>

          <div
            className="tabular"
            style={{ fontSize: "0.8rem", color: "var(--text-secondary)" }}
          >
            {t("stationDetail.minAvgMax")} (24h):{" "}
            <strong>
              {formatStat(detail.stats_24h.temp_min, 1)} /{" "}
              {formatStat(detail.stats_24h.temp_avg, 1)} /{" "}
              {formatStat(detail.stats_24h.temp_max, 1)}
            </strong>{" "}
            {t("common.celsius")}
          </div>
        </div>

        {/* Humidity Card */}
        <div className="glass-card" style={{ display: "grid", gap: "0.6rem" }}>
          <div
            style={{
              display: "flex",
              alignItems: "center",
              justifyContent: "space-between",
              gap: "0.5rem",
            }}
          >
            <span
              style={{
                display: "inline-flex",
                alignItems: "center",
                gap: "0.4rem",
                fontWeight: 600,
                color: "var(--text-secondary)",
              }}
            >
              <Drop size={18} aria-hidden="true" />
              <span>{t("stations.columns.humidity")}</span>
            </span>
            <span
              className={`badge ${
                latest?.valid_th === false
                  ? "badge--danger"
                  : latest?.valid_th === true
                    ? "badge--ok"
                    : "badge--neutral"
              }`}
            >
              {latest?.valid_th === false
                ? t("common.invalid")
                : latest?.valid_th === true
                  ? t("common.valid")
                  : t("common.unknown")}
            </span>
          </div>

          <div style={{ display: "flex", alignItems: "baseline", gap: "0.5rem" }}>
            <span
              className="tabular"
              style={{
                fontSize: "2rem",
                fontWeight: 800,
                color:
                  rhVal === null
                    ? "var(--text-muted)"
                    : rhOutOfRange
                      ? "var(--info)"
                      : "var(--ok)",
              }}
            >
              {rhVal !== null ? rhVal.toFixed(1) : "—"}
            </span>
            <span style={{ color: "var(--text-muted)", fontSize: "0.9rem" }}>
              %RH
            </span>
            {rhOutOfRange ? (
              <span className="badge badge--info">{t("notifications.severity.info")}</span>
            ) : null}
          </div>

          <div
            className="tabular"
            style={{ fontSize: "0.8rem", color: "var(--text-secondary)" }}
          >
            {t("stationDetail.minAvgMax")} (24h):{" "}
            <strong>
              {formatStat(detail.stats_24h.rh_min, 1)} /{" "}
              {formatStat(detail.stats_24h.rh_avg, 1)} /{" "}
              {formatStat(detail.stats_24h.rh_max, 1)}
            </strong>{" "}
            %RH
          </div>
        </div>

        {/* TinyML Anomaly Classification Card */}
        <div className="glass-card" style={{ display: "grid", gap: "0.6rem" }}>
          <div
            style={{
              display: "flex",
              alignItems: "center",
              justifyContent: "space-between",
              gap: "0.5rem",
            }}
          >
            <span
              style={{
                display: "inline-flex",
                alignItems: "center",
                gap: "0.4rem",
                fontWeight: 600,
                color: "var(--text-secondary)",
              }}
            >
              <Cpu size={18} aria-hidden="true" />
              <span>{t("tinyml.title")}</span>
            </span>
            <span
              className={`badge ${
                tinyml.anomaly === true
                  ? "badge--danger"
                  : tinyml.anomaly === false
                    ? "badge--ok"
                    : "badge--neutral"
              } tabular`}
            >
              {t("tinyml.anomalyFlag")}:{" "}
              {tinyml.anomaly === null
                ? t("common.unknown")
                : tinyml.anomaly
                  ? t("tinyml.anomalyTrue")
                  : t("tinyml.anomalyFalse")}
            </span>
          </div>

          <div style={{ display: "flex", flexWrap: "wrap", alignItems: "baseline", gap: "0.5rem" }}>
            <span
              className="tabular"
              style={{
                fontSize: "1.65rem",
                fontWeight: 800,
                color:
                  tinyml.tone === "ok"
                    ? "var(--ok)"
                    : tinyml.tone === "warn"
                      ? "var(--warn)"
                      : tinyml.tone === "info"
                        ? "var(--info)"
                        : tinyml.tone === "danger"
                          ? "var(--danger)"
                          : "var(--text-muted)",
              }}
            >
              {tinyml.label !== null ? `#${tinyml.label}` : "—"}
            </span>
            <span className={`badge badge--${tinyml.tone} tabular`}>
              {tinyml.labelName ?? t("common.unknown")}
            </span>
          </div>

          <div style={{ fontSize: "0.82rem", fontWeight: 600 }}>
            {tinyml.labelName ? t(`tinyml.labels.${tinyml.labelName}`) : t("common.unknown")}
          </div>

          {tinyml.labelName ? (
            <div style={{ fontSize: "0.76rem", color: "var(--text-muted)" }}>
              {t(`tinyml.hints.${tinyml.labelName}`)}
            </div>
          ) : null}
        </div>
      </section>

      {/* Time Range Selector + ECharts Visualizations */}
      <section className="glass-card" style={{ display: "grid", gap: "1rem" }}>
        <div
          style={{
            display: "flex",
            flexWrap: "wrap",
            alignItems: "center",
            justifyContent: "space-between",
            gap: "0.75rem",
          }}
        >
          <h2 style={{ margin: 0, fontSize: "1.15rem" }}>
            {t("stationDetail.telemetryCharts")}
          </h2>
          <div
            role="group"
            aria-label={t("stationDetail.range")}
            style={{ display: "flex", flexWrap: "wrap", gap: "0.4rem" }}
          >
            {TIME_RANGES.map((key) => (
              <button
                key={key}
                type="button"
                className={`btn btn--sm ${range === key ? "btn--primary" : ""}`}
                aria-pressed={range === key}
                onClick={() => handleRangeChange(key)}
              >
                {t(`stationDetail.ranges.${key}`)}
              </button>
            ))}
          </div>
        </div>

        <div
          style={{
            display: "grid",
            gridTemplateColumns: "repeat(auto-fit, minmax(300px, 1fr))",
            gap: "1.25rem",
          }}
        >
          <div style={{ display: "grid", gap: "0.5rem" }}>
            <h3 style={{ margin: 0, fontSize: "0.95rem", color: "var(--text-secondary)" }}>
              {t("home.widgets.co2Trend")}
            </h3>
            <ChartCanvas
              option={co2ChartOption}
              height={290}
              loading={telemetryQuery.isLoading}
              ariaLabel={`${detail.node_id} ${t("home.widgets.co2Trend")}`}
              caption={
                isVi
                  ? `Biểu đồ nồng độ CO2 của trạm ${detail.node_id} trong ${t(`stationDetail.ranges.${range}`)}`
                  : `CO2 concentration trend for ${detail.node_id} over ${t(`stationDetail.ranges.${range}`)}`
              }
            />
          </div>

          <div style={{ display: "grid", gap: "0.5rem" }}>
            <h3 style={{ margin: 0, fontSize: "0.95rem", color: "var(--text-secondary)" }}>
              {t("home.widgets.climateTrend")}
            </h3>
            <ChartCanvas
              option={climateChartOption}
              height={290}
              loading={telemetryQuery.isLoading}
              ariaLabel={`${detail.node_id} ${t("home.widgets.climateTrend")}`}
              caption={
                isVi
                  ? `Biểu đồ nhiệt độ và độ ẩm của trạm ${detail.node_id} trong ${t(`stationDetail.ranges.${range}`)}`
                  : `Temperature and humidity trend for ${detail.node_id} over ${t(`stationDetail.ranges.${range}`)}`
              }
            />
          </div>
        </div>
      </section>

      {/* Station Alerts */}
      <section className="glass-card" style={{ display: "grid", gap: "0.85rem" }}>
        <div
          style={{
            display: "flex",
            alignItems: "center",
            justifyContent: "space-between",
            gap: "0.5rem",
          }}
        >
          <h2 style={{ margin: 0, fontSize: "1.15rem" }}>{t("notifications.title")}</h2>
          <span className="badge badge--neutral tabular">
            {t("notifications.count", { count: mergedAlerts.length })}
          </span>
        </div>

        {alertsQuery.isLoading ? (
          <div style={{ display: "grid", gap: "0.5rem" }} aria-busy="true">
            <SkeletonLine height="2.8rem" />
            <SkeletonLine height="2.8rem" />
          </div>
        ) : mergedAlerts.length === 0 ? (
          <AlertBanner
            variant="ok"
            title={t("notifications.empty")}
            action={<CheckCircle size={18} aria-hidden="true" />}
          />
        ) : (
          <ul className="notif-list">
            {mergedAlerts.map((alert) => {
              const label = formatAlertTitle(alert, t);
              return (
                <li key={alert.id} className="notif-item">
                  <div className="notif-item__top">
                    <div style={{ display: "flex", alignItems: "center", gap: "0.5rem" }}>
                      <span className={`badge badge--${alert.severity}`}>
                        {t(`notifications.severity.${alert.severity}`)}
                      </span>
                      <strong>{label}</strong>
                    </div>
                    <span
                      className="tabular"
                      style={{ fontSize: "0.8rem", color: "var(--text-muted)" }}
                    >
                      {formatTimestamp(alert.received_at, prefs.language)}
                    </span>
                  </div>
                  <div
                    className="tabular"
                    style={{ fontSize: "0.85rem", color: "var(--text-secondary)" }}
                  >
                    {alert.message}
                  </div>
                </li>
              );
            })}
          </ul>
        )}
      </section>

      {/* Connectivity & Status History */}
      <section className="glass-card" style={{ display: "grid", gap: "0.85rem" }}>
        <h2 style={{ margin: 0, fontSize: "1.15rem" }}>
          {t("stationDetail.statusHistory")}
        </h2>
        {statusQuery.isLoading ? (
          <SkeletonCard height={220} />
        ) : statusQuery.isError ? (
          <AlertBanner
            variant="warning"
            title={t("app.errorTitle")}
            description={statusQuery.error.message}
          />
        ) : (
          <DataTable
            caption={t("stationDetail.statusHistory")}
            columns={statusColumns}
            rows={statusQuery.data?.items ?? []}
            rowKey={(row) => String(row.id)}
            initialSortKey="received_at"
            initialSortDir="descending"
            pageSize={10}
          />
        )}
      </section>
    </div>
  );
}
