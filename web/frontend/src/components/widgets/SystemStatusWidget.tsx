import { useMemo } from "react";
import { Link } from "react-router-dom";
import {
  ArrowRight,
  Broadcast,
  CheckCircle,
  Cpu,
  Database,
  WarningOctagon,
} from "@phosphor-icons/react";
import type { AlertItem, OverviewResponse } from "../../api/types";
import { usePrefs } from "../../context/PrefsContext";
import { formatAlertTitle, formatTimestamp, mergeAlerts } from "../../utils/alerts";
import { getTinyMlLabelName, getTinyMlStatus, TelemetryLabel } from "../../utils/tinyml";
import { SkeletonLine } from "../ui/Skeleton";
import type { WidgetInstance } from "./WidgetRegistry";

export interface SystemStatusWidgetProps {
  widget: WidgetInstance;
  overview?: OverviewResponse;
  serverAlerts?: AlertItem[];
  loading?: boolean;
}

export function SystemStatusWidget({
  widget,
  overview,
  serverAlerts = [],
  loading = false,
}: SystemStatusWidgetProps) {
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";
  const stations = overview?.stations ?? [];

  const mergedAlerts = useMemo(
    () => mergeAlerts(serverAlerts, stations, prefs.thresholds),
    [serverAlerts, stations, prefs.thresholds],
  );

  if (loading) {
    return (
      <div style={{ display: "grid", gap: "0.6rem" }} aria-busy="true">
        <SkeletonLine width="60%" height="1.8rem" />
        <SkeletonLine width="85%" height="1rem" />
      </div>
    );
  }

  switch (widget.type) {
    case "sys_stations_count": {
      const online = overview?.summary.online_stations ?? 0;
      const total = overview?.summary.total_stations ?? 0;
      const offline = overview?.summary.offline_stations ?? 0;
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
            <div className="tabular" style={{ fontSize: "clamp(1.45rem, 2.5vw, 1.9rem)", fontWeight: 700, lineHeight: 1.1 }}>
              <span style={{ color: "var(--ok)" }}>{online}</span>
              <span style={{ color: "var(--text-muted)", fontSize: "1.1rem" }}> / {total}</span>
            </div>
            <Broadcast size={20} weight="duotone" style={{ color: "var(--accent)", flexShrink: 0 }} aria-hidden="true" />
          </div>
          <div style={{ display: "flex", flexWrap: "wrap", gap: "0.4rem", alignItems: "center" }}>
            <span className="badge badge--ok tabular">
              {online} {t("home.kpi.online")}
            </span>
            <span className={`badge ${offline > 0 ? "badge--danger" : "badge--neutral"} tabular`}>
              {offline} {t("home.kpi.offline")}
            </span>
          </div>
        </div>
      );
    }

    case "sys_records_count": {
      const totalRecords = overview?.summary.total_records ?? 0;
      const latestAt = overview?.summary.latest_received_at ?? null;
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
            <span className="tabular" style={{ fontSize: "clamp(1.4rem, 2.4vw, 1.85rem)", fontWeight: 700, lineHeight: 1.1 }}>
              {totalRecords.toLocaleString()}
            </span>
            <Database size={20} weight="duotone" style={{ color: "var(--accent)", flexShrink: 0 }} aria-hidden="true" />
          </div>
          <div style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
            <span>{t("landing.stats.lastUpdate")}: </span>
            <span className="tabular">{formatTimestamp(latestAt, prefs.language)}</span>
          </div>
        </div>
      );
    }

    case "sys_alerts_count": {
      const critCount = mergedAlerts.filter((a) => a.severity === "critical").length;
      const warnCount = mergedAlerts.filter((a) => a.severity === "warning").length;
      const infoCount = mergedAlerts.filter((a) => a.severity === "info").length;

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
            <span
              className="tabular"
              style={{
                fontSize: "clamp(1.45rem, 2.5vw, 1.9rem)",
                fontWeight: 700,
                lineHeight: 1.1,
                color: critCount > 0 ? "var(--danger)" : warnCount > 0 ? "var(--warn)" : "var(--ok)",
              }}
            >
              {mergedAlerts.length}
            </span>
            <WarningOctagon
              size={20}
              weight="duotone"
              style={{
                color: critCount > 0 ? "var(--danger)" : warnCount > 0 ? "var(--warn)" : "var(--ok)",
                flexShrink: 0,
              }}
              aria-hidden="true"
            />
          </div>
          <div style={{ display: "flex", flexWrap: "wrap", gap: "0.35rem" }}>
            {mergedAlerts.length === 0 ? (
              <span className="badge badge--ok">{t("common.healthy")}</span>
            ) : (
              <>
                {critCount > 0 ? (
                  <span className="badge badge--danger tabular">
                    {critCount} {t("notifications.severity.critical")}
                  </span>
                ) : null}
                {warnCount > 0 ? (
                  <span className="badge badge--warn tabular">
                    {warnCount} {t("notifications.severity.warning")}
                  </span>
                ) : null}
                {infoCount > 0 ? (
                  <span className="badge badge--info tabular">
                    {infoCount} {t("notifications.severity.info")}
                  </span>
                ) : null}
              </>
            )}
          </div>
        </div>
      );
    }

    case "sys_station_list": {
      if (stations.length === 0) {
        return (
          <div style={{ color: "var(--text-muted)", fontSize: "0.875rem" }}>
            {t("app.noData")}
          </div>
        );
      }
      return (
        <div style={{ display: "grid", gap: "0.55rem", maxBlockSize: "100%", overflow: "auto" }}>
          <ul
            style={{
              listStyle: "none",
              margin: 0,
              padding: 0,
              display: "grid",
              gridTemplateColumns: "repeat(auto-fill, minmax(230px, 1fr))",
              gap: "0.55rem",
            }}
          >
            {stations.map((station) => {
              const latest = station.latest;
              const co2Text =
                latest && latest.co2_ppm !== null && latest.valid_co2 !== false
                  ? `${Math.round(latest.co2_ppm)} ${t("common.ppm")}`
                  : t("common.unknown");
              const tempText =
                latest && latest.temperature_c !== null && latest.valid_th !== false
                  ? `${latest.temperature_c.toFixed(1)}${t("common.celsius")}`
                  : t("common.unknown");
              const rhText =
                latest && latest.humidity_rh !== null && latest.valid_th !== false
                  ? `${latest.humidity_rh.toFixed(0)}${t("common.percent")}`
                  : t("common.unknown");

              return (
                <li key={station.node_id}>
                  <Link
                    to={`/station/${encodeURIComponent(station.node_id)}`}
                    style={{
                      display: "grid",
                      gap: "0.35rem",
                      padding: "0.65rem 0.8rem",
                      borderRadius: "var(--radius-md)",
                      border: "1px solid var(--border-glass)",
                      background: "var(--surface-subtle)",
                      color: "var(--text-primary)",
                      textDecoration: "none",
                    }}
                  >
                    <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", gap: "0.4rem" }}>
                      <strong className="tabular" style={{ fontSize: "0.88rem" }}>
                        {station.node_id}
                      </strong>
                      <div style={{ display: "flex", alignItems: "center", gap: "0.3rem" }}>
                        {station.has_alert ? (
                          <span className="badge badge--danger">{t("common.alert")}</span>
                        ) : null}
                        <span className={`badge ${station.online ? "badge--ok" : "badge--neutral"}`}>
                          {station.online ? t("common.online") : t("common.offline")}
                        </span>
                      </div>
                    </div>
                    <div
                      className="tabular"
                      style={{
                        display: "flex",
                        flexWrap: "wrap",
                        alignItems: "center",
                        justifyContent: "space-between",
                        gap: "0.4rem",
                        fontSize: "0.78rem",
                        color: "var(--text-secondary)",
                      }}
                    >
                      <span>{co2Text} · {tempText} · {rhText}</span>
                      <ArrowRight size={13} aria-hidden="true" />
                    </div>
                  </Link>
                </li>
              );
            })}
          </ul>
        </div>
      );
    }

    case "sys_tinyml_status": {
      const targetStations = widget.config.stationId
        ? stations.filter((s) => s.node_id === widget.config.stationId)
        : stations;
      const telemetryPool = (overview?.recent_telemetry ?? []).filter((pt) =>
        widget.config.stationId ? pt.node_id === widget.config.stationId : true,
      );
      const classCounts = [
        TelemetryLabel.OPTIMAL,
        TelemetryLabel.STOMATAL_CLOSURE,
        TelemetryLabel.FUNGAL_RISK,
        TelemetryLabel.CO2_STARVATION,
        TelemetryLabel.CO2_EXCESS,
      ].map((code) => {
        const enumName = getTinyMlLabelName(code) ?? "OPTIMAL";
        const count = telemetryPool.filter((pt) => getTinyMlStatus(pt).label === code).length;
        return {
          code,
          enumName,
          count,
          tone:
            code === TelemetryLabel.OPTIMAL
              ? "ok"
              : code === TelemetryLabel.FUNGAL_RISK
                ? "info"
                : code === TelemetryLabel.CO2_STARVATION
                  ? "warn"
                  : "danger",
        };
      });

      if (targetStations.length === 0) {
        return (
          <div style={{ color: "var(--text-muted)", fontSize: "0.875rem" }}>
            {t("app.noData")}
          </div>
        );
      }

      return (
        <div style={{ display: "grid", gap: "0.7rem", maxBlockSize: "100%", overflow: "auto" }}>
          <ul
            style={{
              listStyle: "none",
              margin: 0,
              padding: 0,
              display: "grid",
              gridTemplateColumns: "repeat(auto-fill, minmax(260px, 1fr))",
              gap: "0.55rem",
            }}
          >
            {targetStations.map((station) => {
              const ml = getTinyMlStatus(station.latest);
              const labelTitle = ml.labelName
                ? t(`tinyml.labels.${ml.labelName}`)
                : t("common.unknown");
              const hintText = ml.labelName ? t(`tinyml.hints.${ml.labelName}`) : "";
              const anomalyBadgeClass =
                ml.anomaly === true
                  ? "badge--danger"
                  : ml.anomaly === false
                    ? "badge--ok"
                    : "badge--neutral";

              return (
                <li key={station.node_id}>
                  <Link
                    to={`/station/${encodeURIComponent(station.node_id)}`}
                    style={{
                      display: "grid",
                      gap: "0.35rem",
                      padding: "0.65rem 0.8rem",
                      borderRadius: "var(--radius-md)",
                      border: "1px solid var(--border-glass)",
                      background: "var(--surface-subtle)",
                      color: "var(--text-primary)",
                      textDecoration: "none",
                    }}
                  >
                    <div
                      style={{
                        display: "flex",
                        alignItems: "center",
                        justifyContent: "space-between",
                        gap: "0.4rem",
                      }}
                    >
                      <span style={{ display: "inline-flex", alignItems: "center", gap: "0.35rem" }}>
                        <Cpu size={15} weight="duotone" style={{ color: "var(--accent)" }} aria-hidden="true" />
                        <strong className="tabular" style={{ fontSize: "0.88rem" }}>
                          {station.node_id}
                        </strong>
                      </span>
                      <span className={`badge ${anomalyBadgeClass} tabular`}>
                        {t("tinyml.anomalyFlag")}:{" "}
                        {ml.anomaly === null
                          ? t("common.unknown")
                          : ml.anomaly
                            ? t("tinyml.anomalyTrue")
                            : t("tinyml.anomalyFalse")}
                      </span>
                    </div>

                    <div
                      style={{
                        display: "flex",
                        flexWrap: "wrap",
                        alignItems: "center",
                        gap: "0.4rem",
                      }}
                    >
                      <span className={`badge badge--${ml.tone} tabular`}>
                        {ml.label !== null ? `#${ml.label}` : t("common.unknown")}{" "}
                        {ml.labelName ? `· ${ml.labelName}` : ""}
                      </span>
                      <span style={{ fontSize: "0.82rem", fontWeight: 600 }}>{labelTitle}</span>
                    </div>

                    {hintText ? (
                      <div style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
                        {hintText}
                      </div>
                    ) : null}
                  </Link>
                </li>
              );
            })}
          </ul>

          {telemetryPool.length > 0 ? (
            <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "0.4rem" }}>
              <span style={{ fontSize: "0.76rem", color: "var(--text-muted)" }}>
                {t("tinyml.recentDistribution")} ({t("tinyml.samplesCount", { count: telemetryPool.length })}):
              </span>
              {classCounts.map((item) => (
                <span key={item.code} className={`badge badge--${item.tone} tabular`}>
                  #{item.code} {item.enumName}: {item.count}
                </span>
              ))}
            </div>
          ) : null}
        </div>
      );
    }

    case "sys_alerts_list": {
      if (mergedAlerts.length === 0) {
        return (
          <div
            style={{
              display: "flex",
              alignItems: "center",
              gap: "0.55rem",
              padding: "0.75rem",
              borderRadius: "var(--radius-md)",
              background: "var(--ok-bg)",
              color: "var(--ok)",
              fontSize: "0.85rem",
              fontWeight: 600,
            }}
          >
            <CheckCircle size={18} weight="bold" aria-hidden="true" />
            <span>{t("notifications.empty")}</span>
          </div>
        );
      }

      return (
        <ul
          style={{
            listStyle: "none",
            margin: 0,
            padding: 0,
            display: "grid",
            gap: "0.5rem",
            maxBlockSize: "100%",
            overflow: "auto",
          }}
        >
          {mergedAlerts.slice(0, 12).map((alert) => {
            const label = formatAlertTitle(alert, t);
            return (
              <li key={alert.id}>
                <Link
                  to={`/station/${encodeURIComponent(alert.node_id)}`}
                  style={{
                    display: "grid",
                    gap: "0.25rem",
                    padding: "0.55rem 0.7rem",
                    borderRadius: "var(--radius-md)",
                    border: "1px solid var(--border-glass)",
                    background: "var(--surface-subtle)",
                    color: "var(--text-primary)",
                    textDecoration: "none",
                  }}
                >
                  <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", gap: "0.4rem" }}>
                    <span className={`badge badge--${alert.severity}`}>
                      {t(`notifications.severity.${alert.severity}`)}
                    </span>
                    <span className="tabular" style={{ fontSize: "0.74rem", color: "var(--text-muted)" }}>
                      {alert.node_id}
                    </span>
                  </div>
                  <div style={{ fontSize: "0.82rem", fontWeight: 500 }}>{label}</div>
                  <div className="tabular" style={{ fontSize: "0.72rem", color: "var(--text-muted)" }}>
                    {formatTimestamp(alert.received_at, prefs.language)}
                  </div>
                </Link>
              </li>
            );
          })}
          {mergedAlerts.length > 12 ? (
            <li style={{ fontSize: "0.78rem", color: "var(--text-muted)", textAlign: "center" }}>
              +{mergedAlerts.length - 12} {isVi ? "cảnh báo khác" : "more alerts"}
            </li>
          ) : null}
        </ul>
      );
    }

    default:
      return null;
  }
}
