import { useId, useMemo, useState } from "react";
import { Link } from "react-router-dom";
import {
  ArrowsClockwise,
  Broadcast,
  DownloadSimple,
  Eye,
  MagnifyingGlass,
  Warning,
  WifiHigh,
  WifiSlash,
} from "@phosphor-icons/react";
import { buildStationExportUrl } from "../api/client";
import { useOverviewQuery, useStationsQuery } from "../api/queries";
import type { StationStatusFilter, StationSummary } from "../api/types";
import { AlertBanner } from "../components/ui/AlertBanner";
import { DataTable, type DataTableColumn } from "../components/ui/DataTable";
import { SkeletonCard } from "../components/ui/Skeleton";
import { usePrefs } from "../context/PrefsContext";
import { formatTimestamp } from "../utils/alerts";
import { getTinyMlStatus } from "../utils/tinyml";

const STATUS_FILTER_OPTIONS: ReadonlyArray<{
  value: StationStatusFilter;
  labelKey: string;
}> = [
  { value: "all", labelKey: "stations.filterAll" },
  { value: "online", labelKey: "stations.filterOnline" },
  { value: "offline", labelKey: "stations.filterOffline" },
  { value: "alert", labelKey: "stations.filterAlert" },
];

/**
 * Public read-only station directory (`/station`).
 * Strictly supports View and CSV/JSON Export actions only — never edit or delete.
 */
export function StationListPage() {
  const { prefs, t } = usePrefs();
  const searchInputId = useId();
  const [search, setSearch] = useState("");
  const [statusFilter, setStatusFilter] = useState<StationStatusFilter>("all");

  const refetchMs = prefs.refreshMs > 0 ? prefs.refreshMs : false;
  const overviewQuery = useOverviewQuery(refetchMs);
  const stationsQuery = useStationsQuery(
    {
      search: search.trim() || undefined,
      status: statusFilter,
    },
    refetchMs,
  );

  const kpis = useMemo(() => {
    const data = overviewQuery.data;
    const summary = data?.summary;
    const alertStations = data
      ? data.stations.filter((station) => station.has_alert).length
      : 0;
    return {
      total: summary?.total_stations ?? 0,
      online: summary?.online_stations ?? 0,
      offline: summary?.offline_stations ?? 0,
      alerts: alertStations,
    };
  }, [overviewQuery.data]);

  const rows = stationsQuery.data?.items ?? [];

  const columns = useMemo<DataTableColumn<StationSummary>[]>(
    () => [
      {
        key: "node_id",
        header: t("stations.columns.nodeId"),
        sortable: true,
        sortType: "text",
        sortValue: (row) => row.node_id,
        render: (row) => (
          <div style={{ display: "grid", gap: "0.15rem" }}>
            <Link
              to={`/station/${encodeURIComponent(row.node_id)}`}
              className="tabular"
              style={{ fontWeight: 700 }}
            >
              {row.node_id}
            </Link>
            {(row.ip || row.fw) && (
              <span
                className="tabular"
                style={{ fontSize: "0.75rem", color: "var(--text-muted)" }}
              >
                {[row.ip, row.fw].filter(Boolean).join(" · ")}
              </span>
            )}
          </div>
        ),
      },
      {
        key: "status",
        header: t("stations.columns.status"),
        sortable: true,
        sortType: "text",
        sortValue: (row) =>
          row.has_alert ? "alert" : row.online ? "online" : "offline",
        render: (row) => (
          <div style={{ display: "flex", flexWrap: "wrap", gap: "0.35rem" }}>
            <span className={`badge ${row.online ? "badge--ok" : "badge--danger"}`}>
              {row.online ? (
                <WifiHigh size={13} weight="bold" aria-hidden="true" />
              ) : (
                <WifiSlash size={13} weight="bold" aria-hidden="true" />
              )}
              <span>{row.online ? t("common.online") : t("common.offline")}</span>
            </span>
            {row.has_alert ? (
              <span className="badge badge--warn">
                <Warning size={13} weight="bold" aria-hidden="true" />
                <span>{t("common.alert")}</span>
              </span>
            ) : null}
          </div>
        ),
      },
      {
        key: "tinyml",
        header: t("stations.columns.tinyml"),
        sortable: true,
        sortType: "number",
        sortValue: (row) => getTinyMlStatus(row.latest).label,
        render: (row) => {
          const ml = getTinyMlStatus(row.latest);
          if (ml.label === null && ml.anomaly === null) {
            return (
              <span className="tabular" style={{ color: "var(--text-muted)" }}>
                {t("common.unknown")}
              </span>
            );
          }
          const title = ml.labelName ? t(`tinyml.labels.${ml.labelName}`) : "";
          return (
            <div style={{ display: "grid", gap: "0.2rem" }}>
              <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "0.3rem" }}>
                <span className={`badge badge--${ml.tone} tabular`}>
                  {ml.label !== null ? `#${ml.label}` : t("common.unknown")}
                  {ml.labelName ? ` · ${ml.labelName}` : ""}
                </span>
                {ml.anomaly !== null ? (
                  <span
                    className={`badge ${ml.anomaly ? "badge--danger" : "badge--ok"} tabular`}
                  >
                    {ml.anomaly ? t("tinyml.anomalyTrue") : t("tinyml.anomalyFalse")}
                  </span>
                ) : null}
              </div>
              {title ? (
                <span style={{ fontSize: "0.75rem", color: "var(--text-secondary)" }}>
                  {title}
                </span>
              ) : null}
            </div>
          );
        },
      },
      {
        key: "co2_ppm",
        header: t("stations.columns.co2"),
        sortable: true,
        sortType: "number",
        align: "end",
        sortValue: (row) => row.latest?.co2_ppm ?? null,
        render: (row) => {
          const val = row.latest?.co2_ppm;
          const valid = row.latest?.valid_co2;
          if (val === null || val === undefined) {
            return (
              <span className="tabular" style={{ color: "var(--text-muted)" }}>
                {t("common.unknown")}
              </span>
            );
          }
          const isCrit = val >= prefs.thresholds.co2Crit;
          const isWarn = !isCrit && val >= prefs.thresholds.co2Warn;
          const color = isCrit
            ? "var(--danger)"
            : isWarn
              ? "var(--warn)"
              : undefined;
          return (
            <span
              className="tabular"
              style={{
                color,
                fontWeight: isCrit || isWarn ? 700 : 500,
                display: "inline-flex",
                alignItems: "center",
                gap: "0.35rem",
              }}
            >
              <span style={{ whiteSpace: "nowrap" }}>
                {Math.round(val)} {t("common.ppm")}
              </span>
              {valid === false ? (
                <span className="badge badge--danger">{t("common.invalid")}</span>
              ) : null}
            </span>
          );
        },
      },
      {
        key: "temperature_c",
        header: t("stations.columns.temperature"),
        sortable: true,
        sortType: "number",
        align: "end",
        sortValue: (row) => row.latest?.temperature_c ?? null,
        render: (row) => {
          const val = row.latest?.temperature_c;
          if (val === null || val === undefined) {
            return (
              <span className="tabular" style={{ color: "var(--text-muted)" }}>
                {t("common.unknown")}
              </span>
            );
          }
          const outOfRange =
            val < prefs.thresholds.tempMin || val > prefs.thresholds.tempMax;
          return (
            <span
              className="tabular"
              style={{
                color: outOfRange ? "var(--warn)" : undefined,
                fontWeight: outOfRange ? 700 : 500,
              }}
            >
              {val.toFixed(1)}
              {t("common.celsius")}
            </span>
          );
        },
      },
      {
        key: "humidity_rh",
        header: t("stations.columns.humidity"),
        sortable: true,
        sortType: "number",
        align: "end",
        sortValue: (row) => row.latest?.humidity_rh ?? null,
        render: (row) => {
          const val = row.latest?.humidity_rh;
          if (val === null || val === undefined) {
            return (
              <span className="tabular" style={{ color: "var(--text-muted)" }}>
                {t("common.unknown")}
              </span>
            );
          }
          const outOfRange =
            val < prefs.thresholds.rhMin || val > prefs.thresholds.rhMax;
          return (
            <span
              className="tabular"
              style={{
                color: outOfRange ? "var(--info)" : undefined,
                fontWeight: outOfRange ? 700 : 500,
              }}
            >
              {val.toFixed(1)}
              {t("common.percent")}
            </span>
          );
        },
      },
      {
        key: "rssi",
        header: t("stations.columns.rssi"),
        sortable: true,
        sortType: "number",
        align: "end",
        sortValue: (row) => row.latest?.rssi ?? null,
        render: (row) => {
          const val = row.latest?.rssi;
          if (val === null || val === undefined) {
            return (
              <span className="tabular" style={{ color: "var(--text-muted)" }}>
                {t("common.unknown")}
              </span>
            );
          }
          return (
            <span className="tabular" style={{ whiteSpace: "nowrap" }}>
              {val} {t("common.dbm")}
            </span>
          );
        },
      },
      {
        key: "record_count",
        header: t("stations.columns.records"),
        sortable: true,
        sortType: "number",
        align: "end",
        sortValue: (row) => row.record_count,
        render: (row) => (
          <span className="tabular">{row.record_count.toLocaleString()}</span>
        ),
      },
      {
        key: "last_seen_at",
        header: t("stations.columns.lastSeen"),
        sortable: true,
        sortType: "date",
        sortValue: (row) => row.last_seen_at,
        render: (row) => (
          <span className="tabular" style={{ whiteSpace: "nowrap" }}>
            {formatTimestamp(row.last_seen_at, prefs.language)}
          </span>
        ),
      },
      {
        key: "actions",
        header: t("stations.columns.actions"),
        sortable: false,
        render: (row) => (
          <div style={{ display: "inline-flex", flexWrap: "nowrap", gap: "0.35rem" }}>
            <Link
              to={`/station/${encodeURIComponent(row.node_id)}`}
              className="btn btn--sm btn--primary"
              aria-label={`${t("stations.actions.view")} ${row.node_id}`}
            >
              <Eye size={14} weight="bold" aria-hidden="true" />
              <span>{t("stations.actions.view")}</span>
            </Link>
            <a
              href={buildStationExportUrl(row.node_id, { format: "csv" })}
              download
              className="btn btn--sm"
              aria-label={`${t("stations.actions.exportCsv")} ${row.node_id}`}
            >
              <DownloadSimple size={14} weight="bold" aria-hidden="true" />
              <span>{t("stations.actions.exportCsv")}</span>
            </a>
            <a
              href={buildStationExportUrl(row.node_id, { format: "json" })}
              download
              className="btn btn--sm"
              aria-label={`${t("stations.actions.exportJson")} ${row.node_id}`}
            >
              <DownloadSimple size={14} weight="bold" aria-hidden="true" />
              <span>{t("stations.actions.exportJson")}</span>
            </a>
          </div>
        ),
      },
    ],
    [prefs.language, prefs.thresholds, t],
  );

  const handleRefresh = () => {
    void overviewQuery.refetch();
    void stationsQuery.refetch();
  };

  return (
    <div style={{ display: "grid", gap: "1.25rem" }}>
      <header
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "flex-end",
          justifyContent: "space-between",
          gap: "0.75rem",
        }}
      >
        <div>
          <h1 style={{ margin: 0, fontSize: "1.75rem", letterSpacing: "-0.02em" }}>
            {t("stations.title")}
          </h1>
          <p style={{ margin: "0.25rem 0 0", color: "var(--text-secondary)" }}>
            {t("stations.subtitle")}
          </p>
        </div>
        <span className="badge badge--neutral tabular">
          {t("stations.totalCount", { count: stationsQuery.data?.total ?? rows.length })}
        </span>
      </header>

      {/* Overview KPI Cards */}
      <section
        aria-label={t("home.widgets.summary")}
        style={{
          display: "grid",
          gridTemplateColumns: "repeat(auto-fit, minmax(180px, 1fr))",
          gap: "0.9rem",
        }}
      >
        {overviewQuery.isLoading ? (
          <>
            <SkeletonCard height={96} />
            <SkeletonCard height={96} />
            <SkeletonCard height={96} />
            <SkeletonCard height={96} />
          </>
        ) : (
          <>
            <div className="glass-card" style={{ display: "grid", gap: "0.35rem" }}>
              <div
                style={{
                  display: "flex",
                  alignItems: "center",
                  justifyContent: "space-between",
                  color: "var(--text-secondary)",
                  fontSize: "0.85rem",
                  fontWeight: 600,
                }}
              >
                <span>{t("home.kpi.totalStations")}</span>
                <Broadcast size={18} aria-hidden="true" />
              </div>
              <div className="tabular" style={{ fontSize: "1.75rem", fontWeight: 700 }}>
                {kpis.total}
              </div>
            </div>

            <div className="glass-card" style={{ display: "grid", gap: "0.35rem" }}>
              <div
                style={{
                  display: "flex",
                  alignItems: "center",
                  justifyContent: "space-between",
                  color: "var(--ok)",
                  fontSize: "0.85rem",
                  fontWeight: 600,
                }}
              >
                <span>{t("home.kpi.online")}</span>
                <WifiHigh size={18} aria-hidden="true" />
              </div>
              <div className="tabular" style={{ fontSize: "1.75rem", fontWeight: 700 }}>
                {kpis.online}
              </div>
            </div>

            <div className="glass-card" style={{ display: "grid", gap: "0.35rem" }}>
              <div
                style={{
                  display: "flex",
                  alignItems: "center",
                  justifyContent: "space-between",
                  color: "var(--danger)",
                  fontSize: "0.85rem",
                  fontWeight: 600,
                }}
              >
                <span>{t("home.kpi.offline")}</span>
                <WifiSlash size={18} aria-hidden="true" />
              </div>
              <div className="tabular" style={{ fontSize: "1.75rem", fontWeight: 700 }}>
                {kpis.offline}
              </div>
            </div>

            <div className="glass-card" style={{ display: "grid", gap: "0.35rem" }}>
              <div
                style={{
                  display: "flex",
                  alignItems: "center",
                  justifyContent: "space-between",
                  color: "var(--warn)",
                  fontSize: "0.85rem",
                  fontWeight: 600,
                }}
              >
                <span>{t("stations.filterAlert")}</span>
                <Warning size={18} aria-hidden="true" />
              </div>
              <div className="tabular" style={{ fontSize: "1.75rem", fontWeight: 700 }}>
                {kpis.alerts}
              </div>
            </div>
          </>
        )}
      </section>

      {/* Filter Bar */}
      <div className="glass-card">
        <search
          style={{
            display: "flex",
            flexWrap: "wrap",
            alignItems: "center",
            justifyContent: "space-between",
            gap: "0.75rem",
          }}
        >
          <div
            style={{
              position: "relative",
              flex: "1 1 260px",
              display: "flex",
              alignItems: "center",
            }}
          >
            <label htmlFor={searchInputId} className="visually-hidden">
              {t("stations.searchLabel")}
            </label>
            <MagnifyingGlass
              size={16}
              aria-hidden="true"
              style={{
                position: "absolute",
                insetInlineStart: "0.75rem",
                color: "var(--text-muted)",
                pointerEvents: "none",
              }}
            />
            <input
              id={searchInputId}
              name="search"
              type="search"
              className="input"
              value={search}
              onChange={(event) => setSearch(event.target.value)}
              placeholder={t("stations.searchPlaceholder")}
              autoCorrect="off"
              autoCapitalize="none"
              spellCheck={false}
              style={{ width: "100%", paddingInlineStart: "2.2rem" }}
            />
          </div>

          <div
            style={{
              display: "flex",
              flexWrap: "wrap",
              alignItems: "center",
              gap: "0.45rem",
            }}
          >
            {STATUS_FILTER_OPTIONS.map((option) => {
              const active = statusFilter === option.value;
              return (
                <button
                  key={option.value}
                  type="button"
                  className={`btn btn--sm ${active ? "btn--primary" : ""}`}
                  aria-pressed={active}
                  onClick={() => setStatusFilter(option.value)}
                >
                  {t(option.labelKey)}
                </button>
              );
            })}

            <button
              type="button"
              className="btn btn--sm"
              onClick={handleRefresh}
              disabled={stationsQuery.isFetching || overviewQuery.isFetching}
            >
              <ArrowsClockwise size={14} weight="bold" aria-hidden="true" />
              <span>{t("home.refreshNow")}</span>
            </button>
          </div>
        </search>
      </div>

      {/* Error / Table */}
      {stationsQuery.isError ? (
        <AlertBanner
          variant="critical"
          title={t("app.errorTitle")}
          description={stationsQuery.error.message}
          action={
            <button type="button" className="btn btn--sm" onClick={handleRefresh}>
              {t("app.retry")}
            </button>
          }
        />
      ) : stationsQuery.isLoading ? (
        <SkeletonCard height={320} />
      ) : (
        <div className="glass-card" style={{ padding: "0.75rem" }}>
          <DataTable
            caption={t("stations.title")}
            columns={columns}
            rows={rows}
            rowKey={(row) => row.node_id}
            initialSortKey="node_id"
            initialSortDir="ascending"
            pageSize={15}
          />
        </div>
      )}
    </div>
  );
}
