import { useEffect } from "react";
import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { BrowserRouter, Link, Route, Routes, useLocation } from "react-router-dom";
import { PrefsProvider, usePrefs } from "./context/PrefsContext";
import { ToastProvider } from "./context/ToastContext";
import { AppShell } from "./components/layout/AppShell";

const queryClient = new QueryClient({
  defaultOptions: {
    queries: {
      staleTime: 5000,
      retry: 1,
      refetchOnWindowFocus: false,
    },
  },
});

function DocumentTitleSync() {
  const { pathname } = useLocation();
  const { t } = usePrefs();

  useEffect(() => {
    let pageLabel = t("nav.landing");
    if (pathname.startsWith("/home")) pageLabel = t("nav.home");
    else if (pathname.startsWith("/station/")) pageLabel = t("nav.stations");
    else if (pathname.startsWith("/station")) pageLabel = t("nav.stations");
    else if (pathname.startsWith("/settings")) pageLabel = t("nav.settings");
    else if (pathname.startsWith("/about")) pageLabel = t("nav.about");
    else if (pathname.startsWith("/help")) pageLabel = t("nav.help");
    else if (pathname !== "/") pageLabel = t("errors.notFoundTitle");

    document.title = `${pageLabel} | ${t("app.name")}`;
  }, [pathname, t]);

  return null;
}

function PlaceholderRoute({
  titleKey,
  subtitleKey,
}: {
  titleKey: string;
  subtitleKey: string;
}) {
  const { t } = usePrefs();
  return (
    <section className="glass-card" style={{ display: "grid", gap: "0.75rem" }}>
      <h1 style={{ margin: 0, fontSize: "1.6rem" }}>{t(titleKey)}</h1>
      <p style={{ margin: 0, color: "var(--text-secondary)" }}>{t(subtitleKey)}</p>
      <div style={{ display: "flex", gap: "0.65rem", flexWrap: "wrap" }}>
        <Link to="/home" className="btn btn--primary">
          {t("landing.ctaPrimary")}
        </Link>
        <Link to="/station" className="btn">
          {t("landing.ctaSecondary")}
        </Link>
      </div>
    </section>
  );
}

function AppRoutes() {
  return (
    <AppShell>
      <DocumentTitleSync />
      <Routes>
        <Route
          path="/"
          element={<PlaceholderRoute titleKey="landing.title" subtitleKey="landing.subtitle" />}
        />
        <Route
          path="/home"
          element={<PlaceholderRoute titleKey="home.title" subtitleKey="home.subtitle" />}
        />
        <Route
          path="/station"
          element={<PlaceholderRoute titleKey="stations.title" subtitleKey="stations.subtitle" />}
        />
        <Route
          path="/station/:id"
          element={
            <PlaceholderRoute titleKey="stations.title" subtitleKey="stations.subtitle" />
          }
        />
        <Route
          path="/settings"
          element={<PlaceholderRoute titleKey="settings.title" subtitleKey="settings.subtitle" />}
        />
        <Route
          path="/about"
          element={<PlaceholderRoute titleKey="about.title" subtitleKey="about.subtitle" />}
        />
        <Route
          path="/help"
          element={<PlaceholderRoute titleKey="help.title" subtitleKey="help.subtitle" />}
        />
        <Route
          path="/errors"
          element={
            <PlaceholderRoute
              titleKey="errors.notFoundTitle"
              subtitleKey="errors.notFoundDesc"
            />
          }
        />
        <Route
          path="*"
          element={
            <PlaceholderRoute
              titleKey="errors.notFoundTitle"
              subtitleKey="errors.notFoundDesc"
            />
          }
        />
      </Routes>
    </AppShell>
  );
}

export function App() {
  return (
    <QueryClientProvider client={queryClient}>
      <PrefsProvider>
        <ToastProvider>
          <BrowserRouter>
            <AppRoutes />
          </BrowserRouter>
        </ToastProvider>
      </PrefsProvider>
    </QueryClientProvider>
  );
}

export default App;
