import { useCallback, useMemo, useRef, useState } from "react";
import { Link } from "react-router-dom";
import { Responsive, WidthProvider, type Layout, type Layouts } from "react-grid-layout";
import "react-grid-layout/css/styles.css";
import "react-resizable/css/styles.css";
import {
  ArrowCounterClockwise,
  ArrowsClockwise,
  DotsSixVertical,
  GearSix,
  LockSimple,
  PencilSimple,
  Plus,
  Trash,
} from "@phosphor-icons/react";
import { useQueryClient } from "@tanstack/react-query";
import { useAlertsQuery, useOverviewQuery } from "../api/queries";
import { AlertBanner } from "../components/ui/AlertBanner";
import { usePrefs } from "../context/PrefsContext";
import { useToast } from "../context/ToastContext";
import { mergeAlerts } from "../utils/alerts";
import {
  createWidgetInstance,
  getWidgetTitle,
  loadWidgets,
  resetWidgets,
  saveWidgets,
  type WidgetConfig,
  type WidgetInstance,
  type WidgetType,
} from "../components/widgets/WidgetRegistry";
import { ChartTimeseriesWidget, KpiTelemetryWidget } from "../components/widgets/TelemetryWidgets";
import { SystemStatusWidget } from "../components/widgets/SystemStatusWidget";
import { UtilityWidget } from "../components/widgets/UtilityWidgets";
import { WidgetLibraryModal } from "../components/widgets/WidgetLibraryModal";
import { WidgetConfigModal } from "../components/widgets/WidgetConfigModal";

const ResponsiveGridLayout = WidthProvider(Responsive);

const BREAKPOINTS = { lg: 1100, md: 840, sm: 580, xs: 420, xxs: 0 };
const COLS = { lg: 12, md: 12, sm: 6, xs: 2, xxs: 1 };

function buildResponsiveLayouts(widgets: WidgetInstance[]): Layouts {
  const lgLayout: Layout[] = widgets.map((w) => ({
    i: w.id,
    x: w.x,
    y: w.y,
    w: w.w,
    h: w.h,
    minW: w.minW ?? 2,
    minH: w.minH ?? 2,
  }));

  const scaleLayout = (targetCols: number): Layout[] => {
    let cursorY = 0;
    return widgets.map((w, idx) => {
      const scaledW =
        targetCols === 1
          ? 1
          : Math.min(targetCols, Math.max(1, Math.round((w.w / 12) * targetCols)));
      const x = targetCols === 1 ? 0 : (idx * scaledW) % targetCols;
      const y = cursorY;
      if (targetCols === 1 || x + scaledW >= targetCols) {
        cursorY += w.h;
      }
      return {
        i: w.id,
        x,
        y,
        w: scaledW,
        h: w.h,
        minW: Math.min(targetCols, w.minW ?? 1),
        minH: w.minH ?? 2,
      };
    });
  };

  return {
    lg: lgLayout,
    md: lgLayout,
    sm: scaleLayout(6),
    xs: scaleLayout(2),
    xxs: scaleLayout(1),
  };
}

export function HomePage() {
  const { prefs, t } = usePrefs();
  const { showToast } = useToast();
  const queryClient = useQueryClient();
  const isVi = prefs.language === "vi";

  const [widgets, setWidgets] = useState<WidgetInstance[]>(loadWidgets);
  const [isEditing, setIsEditing] = useState(false);
  const [libraryOpen, setLibraryOpen] = useState(false);
  const [configTargetId, setConfigTargetId] = useState<string | null>(null);
  const activeBreakpointRef = useRef<string>(
    typeof window !== "undefined" && window.innerWidth < BREAKPOINTS.md ? "xxs" : "lg",
  );

  const refetchMs = prefs.refreshMs > 0 ? prefs.refreshMs : false;
  const overviewQuery = useOverviewQuery(refetchMs);
  const alertsQuery = useAlertsQuery({ range: "24h", limit: 30 }, refetchMs);

  const overview = overviewQuery.data;
  const stations = overview?.stations ?? [];
  const serverAlerts = alertsQuery.data?.items ?? overview?.recent_alerts ?? [];

  const mergedAlerts = useMemo(
    () => mergeAlerts(serverAlerts, stations, prefs.thresholds),
    [serverAlerts, stations, prefs.thresholds],
  );

  const criticalAlerts = useMemo(
    () => mergedAlerts.filter((a) => a.severity === "critical"),
    [mergedAlerts],
  );

  const responsiveLayouts = useMemo(
    () => buildResponsiveLayouts(widgets),
    [widgets],
  );

  const configTarget = useMemo(
    () => widgets.find((w) => w.id === configTargetId) ?? null,
    [widgets, configTargetId],
  );

  const handleLayoutChange = useCallback(
    (currentLayout: Layout[]) => {
      if (!isEditing) {
        return;
      }
      const bp = activeBreakpointRef.current;
      if (bp !== "lg" && bp !== "md") {
        return;
      }
      if (typeof window !== "undefined" && window.innerWidth < BREAKPOINTS.md) {
        return;
      }
      const byId = new Map(currentLayout.map((item) => [item.i, item]));
      setWidgets((prev) => {
        let changed = false;
        const next = prev.map((w) => {
          const item = byId.get(w.id);
          if (!item) return w;
          if (w.x === item.x && w.y === item.y && w.w === item.w && w.h === item.h) {
            return w;
          }
          changed = true;
          return { ...w, x: item.x, y: item.y, w: item.w, h: item.h };
        });
        if (!changed) return prev;
        saveWidgets(next);
        return next;
      });
    },
    [isEditing],
  );

  const handleAddWidget = useCallback(
    (type: WidgetType) => {
      setWidgets((prev) => {
        const created = createWidgetInstance(type, prev);
        const next = [...prev, created];
        saveWidgets(next);
        return next;
      });
      setLibraryOpen(false);
      showToast({
        variant: "success",
        message: isVi ? "Đã thêm tiện ích vào bảng điều khiển" : "Widget added to dashboard",
      });
    },
    [isVi, showToast],
  );

  const handleSaveConfig = useCallback(
    (widgetId: string, config: WidgetConfig) => {
      setWidgets((prev) => {
        const next = prev.map((w) => (w.id === widgetId ? { ...w, config } : w));
        saveWidgets(next);
        return next;
      });
      showToast({
        variant: "success",
        message: isVi ? "Đã cập nhật cấu hình tiện ích" : "Widget configuration saved",
      });
    },
    [isVi, showToast],
  );

  const handleRemoveWidget = useCallback(
    (widgetId: string) => {
      setWidgets((prev) => {
        const next = prev.filter((w) => w.id !== widgetId);
        saveWidgets(next);
        return next;
      });
      showToast({
        variant: "info",
        message: isVi ? "Đã xóa tiện ích" : "Widget removed",
      });
    },
    [isVi, showToast],
  );

  const handleResetLayout = useCallback(() => {
    const defaults = resetWidgets();
    setWidgets(defaults);
    showToast({
      variant: "info",
      message: isVi ? "Đã khôi phục bố cục mặc định" : "Dashboard layout reset to defaults",
    });
  }, [isVi, showToast]);

  const handleRefreshNow = useCallback(() => {
    void queryClient.invalidateQueries();
    showToast({
      variant: "info",
      message: isVi ? "Đang làm mới dữ liệu..." : "Refreshing telemetry...",
    });
  }, [queryClient, isVi, showToast]);

  const renderWidgetBody = (widget: WidgetInstance) => {
    switch (widget.type) {
      case "kpi_co2":
      case "kpi_temp":
      case "kpi_humidity":
      case "kpi_rssi":
        return (
          <KpiTelemetryWidget
            widget={widget}
            stations={stations}
            loading={overviewQuery.isLoading}
          />
        );
      case "chart_timeseries":
        return (
          <ChartTimeseriesWidget
            widget={widget}
            stations={stations}
            loading={overviewQuery.isLoading}
          />
        );
      case "sys_stations_count":
      case "sys_records_count":
      case "sys_alerts_count":
      case "sys_station_list":
      case "sys_tinyml_status":
      case "sys_alerts_list":
        return (
          <SystemStatusWidget
            widget={widget}
            overview={overview}
            serverAlerts={serverAlerts}
            loading={overviewQuery.isLoading}
          />
        );
      case "action_refresh":
      case "action_settings":
      case "misc_datetime":
        return (
          <UtilityWidget
            widget={widget}
            onRefresh={handleRefreshNow}
            isRefreshing={overviewQuery.isFetching || alertsQuery.isFetching}
            lastUpdatedAt={overviewQuery.dataUpdatedAt || null}
          />
        );
    }
  };

  return (
    <div style={{ display: "grid", gap: "1rem", minWidth: 0 }}>
      <header
        className="glass-card"
        style={{
          display: "flex",
          flexWrap: "wrap",
          alignItems: "center",
          justifyContent: "space-between",
          gap: "0.85rem",
        }}
      >
        <div style={{ display: "grid", gap: "0.2rem" }}>
          <h1 style={{ margin: 0, fontSize: "clamp(1.25rem, 2.5vw, 1.65rem)" }}>
            {t("home.title")}
          </h1>
          <p style={{ margin: 0, fontSize: "0.88rem", color: "var(--text-secondary)" }}>
            {t("home.subtitle")}
          </p>
        </div>

        <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: "0.5rem" }}>
          <button
            type="button"
            className={isEditing ? "btn btn--primary btn--sm" : "btn btn--sm"}
            aria-pressed={isEditing}
            onClick={() => setIsEditing((prev) => !prev)}
          >
            {isEditing ? (
              <LockSimple size={15} weight="bold" aria-hidden="true" />
            ) : (
              <PencilSimple size={15} weight="bold" aria-hidden="true" />
            )}
            <span>{isEditing ? t("home.doneLayout") : t("home.editLayout")}</span>
          </button>

          <button
            type="button"
            className="btn btn--sm"
            onClick={() => setLibraryOpen(true)}
          >
            <Plus size={15} weight="bold" aria-hidden="true" />
            <span>{isVi ? "Thêm tiện ích" : "Add Widget"}</span>
          </button>

          <button
            type="button"
            className="btn btn--sm"
            onClick={handleResetLayout}
          >
            <ArrowCounterClockwise size={15} weight="bold" aria-hidden="true" />
            <span>{t("home.resetLayout")}</span>
          </button>

          <button
            type="button"
            className="btn btn--sm"
            onClick={handleRefreshNow}
            disabled={overviewQuery.isFetching}
          >
            <ArrowsClockwise size={15} weight="bold" aria-hidden="true" />
            <span>{t("home.refreshNow")}</span>
          </button>
        </div>
      </header>

      {!prefs.notifSilent && criticalAlerts.length > 0 ? (
        <AlertBanner
          variant="critical"
          title={
            isVi
              ? `${criticalAlerts.length} cảnh báo nghiêm trọng đang hoạt động`
              : `${criticalAlerts.length} critical alert${criticalAlerts.length > 1 ? "s" : ""} active`
          }
          description={`${criticalAlerts[0].node_id}: ${criticalAlerts[0].message}`}
          action={
            <Link
              to={`/station/${encodeURIComponent(criticalAlerts[0].node_id)}`}
              className="btn btn--sm"
            >
              {t("notifications.viewStation")}
            </Link>
          }
        />
      ) : null}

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
      ) : null}

      {widgets.length === 0 ? (
        <section
          className="glass-card"
          style={{
            display: "grid",
            justifyItems: "center",
            gap: "0.75rem",
            padding: "2.5rem 1.25rem",
            textAlign: "center",
          }}
        >
          <p style={{ margin: 0, color: "var(--text-secondary)" }}>
            {isVi
              ? "Chưa có tiện ích nào trên bảng điều khiển."
              : "No widgets on your dashboard yet."}
          </p>
          <div style={{ display: "flex", flexWrap: "wrap", gap: "0.5rem" }}>
            <button
              type="button"
              className="btn btn--primary"
              onClick={() => setLibraryOpen(true)}
            >
              <Plus size={16} weight="bold" aria-hidden="true" />
              <span>{isVi ? "Thêm tiện ích" : "Add Widget"}</span>
            </button>
            <button type="button" className="btn" onClick={handleResetLayout}>
              <ArrowCounterClockwise size={16} weight="bold" aria-hidden="true" />
              <span>{t("home.resetLayout")}</span>
            </button>
          </div>
        </section>
      ) : (
        <ResponsiveGridLayout
          className="layout"
          layouts={responsiveLayouts}
          breakpoints={BREAKPOINTS}
          cols={COLS}
          rowHeight={76}
          margin={[14, 14]}
          containerPadding={[0, 0]}
          isDraggable={isEditing}
          isResizable={isEditing}
          draggableHandle=".widget-drag-handle"
          onBreakpointChange={(bp) => {
            activeBreakpointRef.current = bp;
          }}
          onLayoutChange={handleLayoutChange}
        >
          {widgets.map((widget) => {
            const widgetTitle = getWidgetTitle(widget, prefs.language);
            return (
              <section
                key={widget.id}
                className="glass-card"
                aria-label={widgetTitle}
                style={{
                  display: "flex",
                  flexDirection: "column",
                  gap: "0.65rem",
                  padding: "1rem 1.1rem",
                  overflow: "hidden",
                  borderColor: isEditing ? "var(--border-strong)" : undefined,
                }}
              >
                <div
                  style={{
                    display: "flex",
                    alignItems: "center",
                    justifyContent: "space-between",
                    gap: "0.45rem",
                    flexShrink: 0,
                  }}
                >
                  <div
                    style={{
                      display: "flex",
                      alignItems: "center",
                      gap: "0.35rem",
                      minInlineSize: 0,
                    }}
                  >
                    {isEditing ? (
                      <span
                        className="widget-drag-handle"
                        style={{
                          display: "inline-flex",
                          alignItems: "center",
                          justifyContent: "center",
                          cursor: "grab",
                          color: "var(--accent)",
                          padding: "0.15rem",
                          borderRadius: "var(--radius-sm)",
                        }}
                        aria-hidden="true"
                      >
                        <DotsSixVertical size={16} weight="bold" />
                      </span>
                    ) : null}
                    <h2
                      style={{
                        margin: 0,
                        fontSize: "0.9rem",
                        fontWeight: 700,
                        color: "var(--text-secondary)",
                        overflow: "hidden",
                        textOverflow: "ellipsis",
                        whiteSpace: "nowrap",
                      }}
                    >
                      {widgetTitle}
                    </h2>
                  </div>

                  <div style={{ display: "flex", alignItems: "center", gap: "0.25rem", flexShrink: 0 }}>
                    <button
                      type="button"
                      className="icon-btn"
                      style={{ minInlineSize: 28, minBlockSize: 28, padding: "0 0.35rem" }}
                      onClick={() => setConfigTargetId(widget.id)}
                      aria-label={`${isVi ? "Cấu hình" : "Configure"} ${widgetTitle}`}
                    >
                      <GearSix size={14} weight="duotone" aria-hidden="true" />
                    </button>
                    {isEditing ? (
                      <button
                        type="button"
                        className="icon-btn"
                        style={{
                          minInlineSize: 28,
                          minBlockSize: 28,
                          padding: "0 0.35rem",
                          color: "var(--danger)",
                        }}
                        onClick={() => handleRemoveWidget(widget.id)}
                        aria-label={`${isVi ? "Xóa" : "Remove"} ${widgetTitle}`}
                      >
                        <Trash size={14} weight="bold" aria-hidden="true" />
                      </button>
                    ) : null}
                  </div>
                </div>

                <div style={{ flex: 1, minBlockSize: 0, overflow: "hidden" }}>
                  {renderWidgetBody(widget)}
                </div>
              </section>
            );
          })}
        </ResponsiveGridLayout>
      )}

      <WidgetLibraryModal
        open={libraryOpen}
        onClose={() => setLibraryOpen(false)}
        onAddWidget={handleAddWidget}
      />

      <WidgetConfigModal
        open={configTarget !== null}
        widget={configTarget}
        stations={stations}
        onClose={() => setConfigTargetId(null)}
        onSave={handleSaveConfig}
      />
    </div>
  );
}
