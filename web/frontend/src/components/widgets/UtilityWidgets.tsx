import { useEffect, useState } from "react";
import { Link } from "react-router-dom";
import { ArrowsClockwise, Clock, GearSix } from "@phosphor-icons/react";
import { usePrefs } from "../../context/PrefsContext";
import type { WidgetInstance } from "./WidgetRegistry";

export interface UtilityWidgetProps {
  widget: WidgetInstance;
  onRefresh?: () => void;
  isRefreshing?: boolean;
  lastUpdatedAt?: number | null;
}

function getTimezoneLabel(now: Date): string {
  try {
    const tzName = Intl.DateTimeFormat().resolvedOptions().timeZone;
    const offsetMinutes = -now.getTimezoneOffset();
    const sign = offsetMinutes >= 0 ? "+" : "-";
    const absMins = Math.abs(offsetMinutes);
    const hrs = String(Math.floor(absMins / 60)).padStart(2, "0");
    const mins = String(absMins % 60).padStart(2, "0");
    return `${tzName} (UTC${sign}${hrs}:${mins})`;
  } catch {
    return "Local";
  }
}

export function UtilityWidget({
  widget,
  onRefresh,
  isRefreshing = false,
  lastUpdatedAt,
}: UtilityWidgetProps) {
  const { prefs, t } = usePrefs();
  const isVi = prefs.language === "vi";
  const [now, setNow] = useState<Date>(() => new Date());

  useEffect(() => {
    if (widget.type !== "misc_datetime") return;
    const timer = window.setInterval(() => {
      setNow(new Date());
    }, 1000);
    return () => window.clearInterval(timer);
  }, [widget.type]);

  switch (widget.type) {
    case "action_refresh": {
      const intervalText =
        prefs.refreshMs > 0
          ? t("settings.refreshSeconds", { seconds: Math.round(prefs.refreshMs / 1000) })
          : t("settings.refreshOff");

      const updatedText = lastUpdatedAt
        ? new Intl.DateTimeFormat(isVi ? "vi-VN" : "en-GB", {
            hour: "2-digit",
            minute: "2-digit",
            second: "2-digit",
          }).format(new Date(lastUpdatedAt))
        : t("common.unknown");

      return (
        <div
          style={{
            display: "flex",
            flexDirection: "column",
            justifyContent: "space-between",
            gap: "0.65rem",
            height: "100%",
          }}
        >
          <div style={{ display: "flex", alignItems: "center", justifyContent: "space-between", gap: "0.5rem" }}>
            <span className="badge badge--neutral">{intervalText}</span>
            <span className="tabular" style={{ fontSize: "0.78rem", color: "var(--text-muted)" }}>
              {updatedText}
            </span>
          </div>
          <button
            type="button"
            className="btn btn--primary"
            onClick={onRefresh}
            disabled={isRefreshing || !onRefresh}
          >
            <ArrowsClockwise size={16} weight="bold" aria-hidden="true" />
            <span>{t("home.refreshNow")}</span>
          </button>
        </div>
      );
    }

    case "action_settings": {
      const themeLabel =
        prefs.theme === "dark"
          ? t("settings.themes.dark")
          : prefs.theme === "light"
            ? t("settings.themes.light")
            : t("settings.themes.auto");
      return (
        <div
          style={{
            display: "flex",
            flexDirection: "column",
            justifyContent: "space-between",
            gap: "0.65rem",
            height: "100%",
          }}
        >
          <div style={{ display: "flex", flexWrap: "wrap", gap: "0.35rem" }}>
            <span className="badge badge--neutral">{themeLabel}</span>
            <span className="badge badge--neutral">{prefs.language.toUpperCase()}</span>
            {prefs.notifSilent ? (
              <span className="badge badge--info">{isVi ? "Tắt biểu ngữ" : "Muted"}</span>
            ) : null}
          </div>
          <Link to="/settings" className="btn">
            <GearSix size={16} weight="duotone" aria-hidden="true" />
            <span>{t("nav.settings")}</span>
          </Link>
        </div>
      );
    }

    case "misc_datetime": {
      const locale = isVi ? "vi-VN" : "en-GB";
      const timeText = new Intl.DateTimeFormat(locale, {
        hour: "2-digit",
        minute: "2-digit",
        second: "2-digit",
        hour12: false,
      }).format(now);
      const dateText = new Intl.DateTimeFormat(locale, {
        weekday: "short",
        year: "numeric",
        month: "short",
        day: "numeric",
      }).format(now);
      const tzLabel = getTimezoneLabel(now);

      return (
        <div
          style={{
            display: "flex",
            flexDirection: "column",
            justifyContent: "space-between",
            gap: "0.45rem",
            height: "100%",
          }}
        >
          <div style={{ display: "flex", alignItems: "baseline", justifyContent: "space-between", gap: "0.5rem" }}>
            <time
              dateTime={now.toISOString()}
              className="tabular"
              style={{ fontSize: "clamp(1.4rem, 2.5vw, 1.85rem)", fontWeight: 700, lineHeight: 1.1 }}
            >
              {timeText}
            </time>
            <Clock size={20} weight="duotone" style={{ color: "var(--accent)", flexShrink: 0 }} aria-hidden="true" />
          </div>
          <div style={{ display: "grid", gap: "0.15rem", fontSize: "0.78rem", color: "var(--text-secondary)" }}>
            <span>{dateText}</span>
            <span className="tabular" style={{ color: "var(--text-muted)" }}>
              {tzLabel}
            </span>
          </div>
        </div>
      );
    }

    default:
      return null;
  }
}
