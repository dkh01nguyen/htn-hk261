import { Component, useEffect, type ErrorInfo, type ReactNode } from "react";
import { QueryClient, QueryClientProvider } from "@tanstack/react-query";
import { BrowserRouter, Route, Routes, useLocation } from "react-router-dom";
import { PrefsProvider, usePrefs } from "./context/PrefsContext";
import { ToastProvider } from "./context/ToastContext";
import { AppShell } from "./components/layout/AppShell";
import { LandingPage } from "./pages/LandingPage";
import { HomePage } from "./pages/HomePage";
import { StationListPage } from "./pages/StationListPage";
import { StationDetailPage } from "./pages/StationDetailPage";
import { SettingsPage } from "./pages/SettingsPage";
import { AboutPage } from "./pages/AboutPage";
import { HelpPage } from "./pages/HelpPage";
import { ErrorPage } from "./pages/ErrorPage";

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

class AppErrorBoundary extends Component<
  { children: ReactNode },
  { error: Error | null }
> {
  state: { error: Error | null } = { error: null };

  static getDerivedStateFromError(error: Error) {
    return { error };
  }

  componentDidCatch(error: Error, info: ErrorInfo) {
    console.error("UI boundary caught error:", error, info);
  }

  render() {
    if (this.state.error) {
      return (
        <AppShell>
          <ErrorPage defaultCode="500" />
        </AppShell>
      );
    }
    return this.props.children;
  }
}

function AppRoutes() {
  return (
    <AppShell>
      <DocumentTitleSync />
      <Routes>
        <Route path="/" element={<LandingPage />} />
        <Route path="/home" element={<HomePage />} />
        <Route path="/station" element={<StationListPage />} />
        <Route path="/station/:id" element={<StationDetailPage />} />
        <Route path="/settings" element={<SettingsPage />} />
        <Route path="/about" element={<AboutPage />} />
        <Route path="/help" element={<HelpPage />} />
        <Route path="/errors" element={<ErrorPage />} />
        <Route path="*" element={<ErrorPage defaultCode="404" />} />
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
            <AppErrorBoundary>
              <AppRoutes />
            </AppErrorBoundary>
          </BrowserRouter>
        </ToastProvider>
      </PrefsProvider>
    </QueryClientProvider>
  );
}

export default App;
