import { useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import { Link } from "react-router-dom";
import {
  Bell,
  Leaf,
  List,
  Moon,
  Sun,
  Translate,
} from "@phosphor-icons/react";
import { usePrefs } from "../../context/PrefsContext";
import { useAlertsQuery, useOverviewQuery } from "../../api/queries";
import { mergeAlerts } from "../../utils/alerts";
import { HcmutLogoLink } from "../ui/HcmutLogoLink";
import { NavigationModal } from "./NavigationModal";
import { NotificationModal } from "./NotificationModal";

export interface AppShellProps {
  children: ReactNode;
  quickToolbar?: ReactNode;
}

export function AppShell({ children, quickToolbar }: AppShellProps) {
  const { prefs, resolvedTheme, toggleTheme, toggleLanguage, t } = usePrefs();
  const [navOpen, setNavOpen] = useState(false);
  const [notifOpen, setNotifOpen] = useState(false);
  const [headerHidden, setHeaderHidden] = useState(false);
  const lastScrollYRef = useRef(0);

  const refetchMs = prefs.refreshMs > 0 ? prefs.refreshMs : false;
  const alertsQuery = useAlertsQuery({ range: "24h", limit: 30 }, refetchMs);
  const overviewQuery = useOverviewQuery(refetchMs);

  const alertCount = useMemo(() => {
    const serverAlerts = alertsQuery.data?.items ?? [];
    const stations = overviewQuery.data?.stations ?? [];
    return mergeAlerts(serverAlerts, stations, prefs.thresholds).length;
  }, [alertsQuery.data?.items, overviewQuery.data?.stations, prefs.thresholds]);

  useEffect(() => {
    if (typeof window === "undefined") return;

    const handleScroll = () => {
      const currentY = window.scrollY;
      if (currentY <= 40) {
        setHeaderHidden(false);
      } else if (currentY > lastScrollYRef.current + 12) {
        setHeaderHidden(true);
      } else if (currentY < lastScrollYRef.current - 8) {
        setHeaderHidden(false);
      }
      lastScrollYRef.current = currentY;
    };

    window.addEventListener("scroll", handleScroll, { passive: true });
    return () => window.removeEventListener("scroll", handleScroll);
  }, []);

  return (
    <div className="app-shell">
      <a href="#main-content" className="skip-link visually-hidden">
        {t("app.skipToContent")}
      </a>

      <header
        className={headerHidden ? "app-header app-header--hidden" : "app-header"}
      >
        <div className="app-header__inner">
          <Link to="/home" className="app-brand">
            <span className="app-brand__mark" aria-hidden="true">
              <Leaf size={18} weight="duotone" />
            </span>
            <span>{t("app.name")}</span>
          </Link>

          {quickToolbar ? (
            <div className="app-header__toolbar">{quickToolbar}</div>
          ) : null}

          <div className="app-header__actions">
            <button
              type="button"
              className="icon-btn"
              onClick={toggleTheme}
              aria-label={t("header.themeToggle")}
              aria-pressed={resolvedTheme === "dark"}
            >
              {resolvedTheme === "dark" ? (
                <Sun size={18} weight="duotone" aria-hidden="true" />
              ) : (
                <Moon size={18} weight="duotone" aria-hidden="true" />
              )}
            </button>

            <button
              type="button"
              className="icon-btn"
              onClick={toggleLanguage}
              aria-label={t("header.languageToggle")}
            >
              <Translate size={16} weight="duotone" aria-hidden="true" />
              <span className="tabular">{prefs.language.toUpperCase()}</span>
            </button>

            <button
              type="button"
              className="icon-btn"
              onClick={() => setNotifOpen(true)}
              aria-label={
                alertCount > 0
                  ? `${t("header.notifications")} (${t("header.unreadAlerts", { count: alertCount })})`
                  : t("header.notifications")
              }
            >
              <Bell size={18} weight="duotone" aria-hidden="true" />
              {alertCount > 0 ? (
                <span className="icon-btn__badge" aria-hidden="true">
                  {alertCount > 99 ? "99+" : alertCount}
                </span>
              ) : null}
            </button>

            <button
              type="button"
              className="icon-btn"
              onClick={() => setNavOpen(true)}
              aria-label={t("header.openMenu")}
            >
              <List size={18} weight="bold" aria-hidden="true" />
              <span className="visually-hidden">{t("nav.menu")}</span>
            </button>
          </div>
        </div>
      </header>

      <main id="main-content" tabIndex={-1} className="app-main">
        {children}
      </main>

      <footer className="app-footer">
        <div className="app-footer__inner">
          <div className="app-footer__left">
            <HcmutLogoLink />
            <span>{t("footer.copyright")}</span>
            <span className="badge badge--neutral">{t("footer.license")}</span>
          </div>
          <nav className="app-footer__links" aria-label="Footer">
            <a
              href="https://github.com/HCMUT-CO3053-261-18/miotGarden"
              target="_blank"
              rel="noopener noreferrer"
            >
              {t("footer.github")}
            </a>
            <Link to="/about">{t("footer.about")}</Link>
            <Link to="/help">{t("footer.help")}</Link>
          </nav>
        </div>
      </footer>

      <NavigationModal open={navOpen} onClose={() => setNavOpen(false)} />
      <NotificationModal open={notifOpen} onClose={() => setNotifOpen(false)} />
    </div>
  );
}
