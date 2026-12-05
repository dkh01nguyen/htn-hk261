import { useMemo } from "react";
import { Link } from "react-router-dom";
import { ArrowRight, BellSlash, CheckCircle } from "@phosphor-icons/react";
import { Modal } from "../ui/Modal";
import { useAlertsQuery, useOverviewQuery } from "../../api/queries";
import { usePrefs } from "../../context/PrefsContext";
import { formatTimestamp, mergeAlerts } from "../../utils/alerts";
import { AlertBanner } from "../ui/AlertBanner";
import { SkeletonLine } from "../ui/Skeleton";

export interface NotificationModalProps {
  open: boolean;
  onClose: () => void;
}

export function NotificationModal({ open, onClose }: NotificationModalProps) {
  const { prefs, t } = usePrefs();
  const refetchMs = prefs.refreshMs > 0 ? prefs.refreshMs : false;
  const alertsQuery = useAlertsQuery({ range: "24h", limit: 50 }, open ? refetchMs : false);
  const overviewQuery = useOverviewQuery(open ? refetchMs : false);

  const mergedAlerts = useMemo(() => {
    const serverAlerts = alertsQuery.data?.items ?? [];
    const stations = overviewQuery.data?.stations ?? [];
    return mergeAlerts(serverAlerts, stations, prefs.thresholds);
  }, [alertsQuery.data?.items, overviewQuery.data?.stations, prefs.thresholds]);

  return (
    <Modal open={open} onClose={onClose} title={t("notifications.title")} wide>
      <div style={{ display: "grid", gap: "0.9rem" }}>
        <p style={{ margin: 0, fontSize: "0.875rem", color: "var(--text-secondary)" }}>
          {t("notifications.subtitle")}
        </p>

        {prefs.notifSilent ? (
          <AlertBanner
            variant="info"
            title={t("notifications.silentNotice")}
            action={<BellSlash size={18} aria-hidden="true" />}
          />
        ) : null}

        {alertsQuery.isLoading ? (
          <div style={{ display: "grid", gap: "0.6rem" }} aria-busy="true">
            <SkeletonLine height="3.2rem" />
            <SkeletonLine height="3.2rem" />
            <SkeletonLine height="3.2rem" />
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
              const translatedCode = t(`notifications.codes.${alert.code}`);
              const label =
                translatedCode !== `notifications.codes.${alert.code}`
                  ? translatedCode
                  : alert.message;
              return (
                <li key={alert.id} className="notif-item">
                  <div className="notif-item__top">
                    <div style={{ display: "flex", alignItems: "center", gap: "0.5rem" }}>
                      <span className={`badge badge--${alert.severity}`}>
                        {t(`notifications.severity.${alert.severity}`)}
                      </span>
                      <strong className="tabular">{alert.node_id}</strong>
                    </div>
                    <span className="tabular" style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
                      {formatTimestamp(alert.received_at, prefs.language)}
                    </span>
                  </div>
                  <div style={{ fontSize: "0.875rem" }}>{label}</div>
                  <div className="notif-item__meta">
                    <span className="tabular">{alert.message}</span>
                    <Link
                      to={`/station/${encodeURIComponent(alert.node_id)}`}
                      className="btn btn--sm"
                      onClick={onClose}
                    >
                      <span>{t("notifications.viewStation")}</span>
                      <ArrowRight size={13} aria-hidden="true" />
                    </Link>
                  </div>
                </li>
              );
            })}
          </ul>
        )}
      </div>
    </Modal>
  );
}
