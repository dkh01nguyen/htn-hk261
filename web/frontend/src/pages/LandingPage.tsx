import { useMemo } from "react";
import { Link } from "react-router-dom";
import {
  ArrowRight,
  Broadcast,
  ChartLineUp,
  Database,
  Pulse,
  SlidersHorizontal,
  WarningOctagon,
} from "@phosphor-icons/react";
import { useAlertsQuery, useOverviewQuery } from "../api/queries";
import { AlertBanner } from "../components/ui/AlertBanner";
import { HcmutLogoLink } from "../components/ui/HcmutLogoLink";
import { SkeletonLine } from "../components/ui/Skeleton";
import { usePrefs } from "../context/PrefsContext";
import { formatTimestamp, mergeAlerts } from "../utils/alerts";

export function LandingPage() {
  const { prefs, t } = usePrefs();
  const refetchMs = prefs.refreshMs > 0 ? prefs.refreshMs : false;
  const overviewQuery = useOverviewQuery(refetchMs);
  const alertsQuery = useAlertsQuery({ range: "24h", limit: 30 }, refetchMs);

  const overview = overviewQuery.data;
  const stations = overview?.stations ?? [];

  const mergedAlerts = useMemo(
    () =>
      mergeAlerts(
        alertsQuery.data?.items ?? overview?.recent_alerts ?? [],
        stations,
        prefs.thresholds,
      ),
    [alertsQuery.data?.items, overview?.recent_alerts, stations, prefs.thresholds],
  );

  const latestPoint = useMemo(() => {
    if (overview?.recent_telemetry && overview.recent_telemetry.length > 0) {
      return overview.recent_telemetry[0];
    }
    return stations.find((s) => s.latest)?.latest ?? null;
  }, [overview?.recent_telemetry, stations]);

  const latestReadingSummary = useMemo(() => {
    if (!latestPoint) return t("common.unknown");
    const parts: string[] = [];
    if (latestPoint.co2_ppm !== null && latestPoint.valid_co2 !== false) {
      parts.push(`${Math.round(latestPoint.co2_ppm)} ${t("common.ppm")}`);
    }
    if (latestPoint.temperature_c !== null && latestPoint.valid_th !== false) {
      parts.push(`${latestPoint.temperature_c.toFixed(1)}${t("common.celsius")}`);
    }
    if (latestPoint.humidity_rh !== null && latestPoint.valid_th !== false) {
      parts.push(`${latestPoint.humidity_rh.toFixed(0)}${t("common.percent")}`);
    }
    return parts.length > 0 ? parts.join(" · ") : t("common.unknown");
  }, [latestPoint, t]);

  const features = [
    {
      icon: Pulse,
      title: t("landing.features.telemetryTitle"),
      desc: t("landing.features.telemetryDesc"),
    },
    {
      icon: ChartLineUp,
      title: t("landing.features.analyticsTitle"),
      desc: t("landing.features.analyticsDesc"),
    },
    {
      icon: SlidersHorizontal,
      title: t("landing.features.zenTitle"),
      desc: t("landing.features.zenDesc"),
    },
  ];

  return (
    <div style={{ display: "grid", gap: "1.5rem" }}>
      <section
        className="glass-card"
        style={{
          display: "grid",
          gap: "1.35rem",
          padding: "clamp(1.35rem, 3.5vw, 2.5rem)",
        }}
      >
        <div
          style={{
            display: "flex",
            flexWrap: "wrap",
            alignItems: "center",
            justifyContent: "space-between",
            gap: "0.75rem",
          }}
        >
          <span className="badge badge--ok">{t("landing.badge")}</span>
          <HcmutLogoLink />
        </div>

        <div style={{ display: "grid", gap: "0.75rem", maxInlineSize: "68ch" }}>
          <h1
            style={{
              margin: 0,
              fontSize: "clamp(1.75rem, 4vw, 2.75rem)",
              lineHeight: 1.12,
              letterSpacing: "-0.025em",
            }}
          >
            {t("landing.title")}
          </h1>
          <p
            style={{
              margin: 0,
              fontSize: "clamp(0.95rem, 1.5vw, 1.08rem)",
              color: "var(--text-secondary)",
              lineHeight: 1.6,
            }}
          >
            {t("landing.subtitle")}
          </p>
        </div>

        <div style={{ display: "flex", flexWrap: "wrap", gap: "0.75rem" }}>
          <Link to="/home" className="btn btn--primary">
            <span>{t("landing.ctaPrimary")}</span>
            <ArrowRight size={16} weight="bold" aria-hidden="true" />
          </Link>
          <Link to="/station" className="btn">
            <Broadcast size={16} weight="duotone" aria-hidden="true" />
            <span>{t("landing.ctaSecondary")}</span>
          </Link>
        </div>

        {overviewQuery.isError ? (
          <AlertBanner
            variant="warning"
            title={t("app.errorTitle")}
            description={overviewQuery.error instanceof Error ? overviewQuery.error.message : undefined}
            action={
              <button
                type="button"
                className="btn btn--sm"
                onClick={() => void overviewQuery.refetch()}
              >
                {t("app.retry")}
              </button>
            }
          />
        ) : (
          <div
            style={{
              display: "grid",
              gridTemplateColumns: "repeat(auto-fit, minmax(190px, 1fr))",
              gap: "0.85rem",
              paddingTop: "0.5rem",
              borderTop: "1px solid var(--border-glass)",
            }}
          >
            <div
              style={{
                padding: "0.85rem 1rem",
                borderRadius: "var(--radius-md)",
                border: "1px solid var(--border-glass)",
                background: "var(--surface-subtle)",
                display: "grid",
                gap: "0.3rem",
              }}
            >
              <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", fontSize: "0.8rem", color: "var(--text-secondary)" }}>
                <span>{t("landing.stats.stationsOnline")}</span>
                <Broadcast size={16} weight="duotone" style={{ color: "var(--accent)" }} aria-hidden="true" />
              </div>
              {overviewQuery.isLoading ? (
                <SkeletonLine width="55%" height="1.5rem" />
              ) : (
                <div className="tabular" style={{ fontSize: "1.35rem", fontWeight: 700 }}>
                  <span style={{ color: "var(--ok)" }}>{overview?.summary.online_stations ?? 0}</span>
                  <span style={{ color: "var(--text-muted)", fontSize: "0.95rem" }}>
                    {" "}
                    / {overview?.summary.total_stations ?? 0}
                  </span>
                </div>
              )}
            </div>

            <div
              style={{
                padding: "0.85rem 1rem",
                borderRadius: "var(--radius-md)",
                border: "1px solid var(--border-glass)",
                background: "var(--surface-subtle)",
                display: "grid",
                gap: "0.3rem",
              }}
            >
              <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", fontSize: "0.8rem", color: "var(--text-secondary)" }}>
                <span>{t("landing.stats.totalRecords")}</span>
                <Database size={16} weight="duotone" style={{ color: "var(--accent)" }} aria-hidden="true" />
              </div>
              {overviewQuery.isLoading ? (
                <SkeletonLine width="65%" height="1.5rem" />
              ) : (
                <div className="tabular" style={{ fontSize: "1.35rem", fontWeight: 700 }}>
                  {(overview?.summary.total_records ?? 0).toLocaleString()}
                </div>
              )}
            </div>

            <div
              style={{
                padding: "0.85rem 1rem",
                borderRadius: "var(--radius-md)",
                border: "1px solid var(--border-glass)",
                background: "var(--surface-subtle)",
                display: "grid",
                gap: "0.3rem",
              }}
            >
              <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", fontSize: "0.8rem", color: "var(--text-secondary)" }}>
                <span>{t("landing.stats.activeAnomalies")}</span>
                <WarningOctagon
                  size={16}
                  weight="duotone"
                  style={{ color: mergedAlerts.length > 0 ? "var(--warn)" : "var(--ok)" }}
                  aria-hidden="true"
                />
              </div>
              {overviewQuery.isLoading ? (
                <SkeletonLine width="40%" height="1.5rem" />
              ) : (
                <div
                  className="tabular"
                  style={{
                    fontSize: "1.35rem",
                    fontWeight: 700,
                    color: mergedAlerts.length > 0 ? "var(--warn)" : "var(--ok)",
                  }}
                >
                  {mergedAlerts.length}
                </div>
              )}
            </div>

            <div
              style={{
                padding: "0.85rem 1rem",
                borderRadius: "var(--radius-md)",
                border: "1px solid var(--border-glass)",
                background: "var(--surface-subtle)",
                display: "grid",
                gap: "0.3rem",
              }}
            >
              <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", fontSize: "0.8rem", color: "var(--text-secondary)" }}>
                <span>{t("landing.stats.lastUpdate")}</span>
                <Pulse size={16} weight="duotone" style={{ color: "var(--accent)" }} aria-hidden="true" />
              </div>
              {overviewQuery.isLoading ? (
                <SkeletonLine width="80%" height="1.5rem" />
              ) : (
                <div style={{ display: "grid", gap: "0.15rem" }}>
                  <div className="tabular" style={{ fontSize: "0.95rem", fontWeight: 700 }}>
                    {latestReadingSummary}
                  </div>
                  <div className="tabular" style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}>
                    {formatTimestamp(overview?.summary.latest_received_at, prefs.language)}
                  </div>
                </div>
              )}
            </div>
          </div>
        )}
      </section>

      <section
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(auto-fit, minmax(250px, 1fr))",
          gap: "1rem",
        }}
      >
        {features.map((feature) => {
          const Icon = feature.icon;
          return (
            <article
              key={feature.title}
              className="glass-card"
              style={{ display: "grid", gap: "0.65rem", alignContent: "start" }}
            >
              <div
                style={{
                  inlineSize: 40,
                  blockSize: 40,
                  borderRadius: "var(--radius-md)",
                  background: "var(--accent-soft)",
                  border: "1px solid var(--border-glass)",
                  color: "var(--accent)",
                  display: "inline-flex",
                  alignItems: "center",
                  justifyContent: "center",
                }}
                aria-hidden="true"
              >
                <Icon size={20} weight="duotone" />
              </div>
              <h2 style={{ margin: 0, fontSize: "1.05rem", fontWeight: 700 }}>
                {feature.title}
              </h2>
              <p style={{ margin: 0, fontSize: "0.9rem", color: "var(--text-secondary)", lineHeight: 1.55 }}>
                {feature.desc}
              </p>
            </article>
          );
        })}
      </section>
    </div>
  );
}
